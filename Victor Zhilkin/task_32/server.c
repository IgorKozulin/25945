/*
 * Задача 32: та же задача 31, но вместо poll() — асинхронный ввод-вывод
 * (POSIX AIO: aio_read / aio_error / aio_return).
 *
 * Протокол: первый байт от клиента — режим:
 *   'U' — базовое задание: перевод в ВЕРХНИЙ регистр;
 *   'B' — доп. задание (клиент 1): 1 символ в секунду, звуковой сигнал ('\a')
 *         на каждую заглавную букву;
 *   'L' — доп. задание (клиент 2): 1 символ в секунду, перевод в нижний
 *         регистр.
 *
 * На каждого клиента ставится заявка aio_read() ровно на 1 байт.
 * Для режимов B/L после обработки символа следующая заявка ставится
 * только через секунду (поле next_ms) — так получается "1 символ/сек"
 * без блокировки остальных клиентов.
 *
 * Уведомление — SIGEV_NONE + опрос aio_error() в главном цикле
 * (на Solaris/Illumos SIGEV_SIGNAL для сокетов работает ненадёжно).
 */
#include <aio.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#define SOCKET_PATH "./socket"
#define MAX_CLIENTS 100
#define CHAR_INTERVAL_MS 1000 /* 1 символ в секунду */
#define LOOP_PAUSE_MS 10      /* пауза в цикле опроса */

#define MODE_NONE 0
#define MODE_UPPER 'U'
#define MODE_BEEP 'B'
#define MODE_LOWER 'L'

struct client {
  int fd;          /* -1 — слот свободен */
  struct aiocb cb; /* заявка на асинхронное чтение */
  char byte;       /* буфер ровно на 1 байт */
  int active;      /* 1 — заявка поставлена и ещё не забрана */
  int id;
  char mode;         /* MODE_NONE, пока не пришёл первый байт */
  long long next_ms; /* раньше этого момента новую заявку не ставим */
  long chars;
  long beeps;
};

static struct client clients[MAX_CLIENTS];
static int active_clients = 0;
static volatile sig_atomic_t keep_running = 1;

static void on_signal(int sig) {
  (void)sig;
  keep_running = 0;
}

static long long now_ms(void) {
  struct timespec ts;
#ifdef CLOCK_MONOTONIC
  clock_gettime(CLOCK_MONOTONIC, &ts);
#else
  clock_gettime(CLOCK_REALTIME, &ts);
#endif
  return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void sleep_ms(long ms) {
  struct timespec ts;
  ts.tv_sec = ms / 1000;
  ts.tv_nsec = (ms % 1000) * 1000000L;
  nanosleep(&ts, NULL); /* прерывание сигналом нас устраивает */
}

static ssize_t write_all(int fd, const void *buf, size_t count) {
  size_t total_written = 0;
  const char *ptr = (const char *)buf;

  while (total_written < count) {
    ssize_t written = write(fd, ptr + total_written, count - total_written);
    if (written < 0) {
      if (errno == EINTR) {
        continue;
      }
      return -1;
    }
    total_written += (size_t)written;
  }
  return (ssize_t)total_written;
}

static void describe_char(unsigned char c, char *out, size_t size) {
  if (c == '\n') {
    snprintf(out, size, "\\n");
  } else if (c == '\r') {
    snprintf(out, size, "\\r");
  } else if (c == '\t') {
    snprintf(out, size, "\\t");
  } else if (isprint(c)) {
    snprintf(out, size, "%c", c);
  } else {
    snprintf(out, size, "\\x%02X", c);
  }
}

/* Обработка одного символа в режимах BEEP / LOWER */
static void process_char(struct client *c, unsigned char ch) {
  char shown[8], lowered[8], line[160];
  int len;

  describe_char(ch, shown, sizeof(shown));
  c->chars++;

  if (c->mode == MODE_BEEP) {
    if (isupper(ch)) {
      c->beeps++;
      len = snprintf(line, sizeof(line),
                     "[Клиент %d | BEEP ] '%s' -> заглавная, СИГНАЛ!\a\n",
                     c->id, shown);
    } else {
      len = snprintf(line, sizeof(line), "[Клиент %d | BEEP ] '%s'\n", c->id,
                     shown);
    }
  } else {
    describe_char((unsigned char)tolower(ch), lowered, sizeof(lowered));
    len = snprintf(line, sizeof(line), "[Клиент %d | LOWER] '%s' -> '%s'\n",
                   c->id, shown, lowered);
  }

  if (len > 0) {
    write_all(STDOUT_FILENO, line, (size_t)len);
  }
}

static void free_slot(struct client *c, const char *reason) {
  if (c->active) {
    aio_cancel(c->fd, &c->cb);
    c->active = 0;
  }
  close(c->fd);
  c->fd = -1;
  active_clients--;

  printf("[СЕРВЕР] Клиент %d отключился (%s)", c->id, reason);
  if (c->mode == MODE_BEEP || c->mode == MODE_LOWER) {
    printf(". Обработано символов: %ld", c->chars);
    if (c->mode == MODE_BEEP) {
      printf(", сигналов: %ld", c->beeps);
    }
  }
  printf(". Осталось: %d\n", active_clients);
  fflush(stdout);
}

/* Поставить заявку на чтение 1 байта. 0 — успех, -1 — ошибка. */
static int arm_read(struct client *c) {
  memset(&c->cb, 0, sizeof(c->cb));
  c->cb.aio_fildes = c->fd;
  c->cb.aio_buf = &c->byte;
  c->cb.aio_nbytes = 1;
  c->cb.aio_offset = 0;
  c->cb.aio_sigevent.sigev_notify = SIGEV_NONE;

  if (aio_read(&c->cb) == -1) {
    if (errno != EAGAIN && errno != EINPROGRESS) {
      perror("aio_read");
      return -1;
    }
  }
  c->active = 1;
  return 0;
}

static void accept_clients(int server_fd, int *next_id) {
  for (;;) {
    int new_fd = accept(server_fd, NULL, NULL);
    int cflags, i;

    if (new_fd == -1) {
      if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
        perror("accept");
      }
      return;
    }

    for (i = 0; i < MAX_CLIENTS; i++) {
      if (clients[i].fd == -1) {
        break;
      }
    }
    if (i == MAX_CLIENTS) {
      fprintf(stderr, "[СЕРВЕР] Слишком много клиентов, отказ.\n");
      close(new_fd);
      continue;
    }

    /* Критично для Solaris: клиентский сокет должен быть блокирующим */
    cflags = fcntl(new_fd, F_GETFL, 0);
    if (cflags != -1) {
      fcntl(new_fd, F_SETFL, cflags & ~O_NONBLOCK);
    }

    clients[i].fd = new_fd;
    clients[i].id = (*next_id)++;
    clients[i].active = 0;
    clients[i].mode = MODE_NONE;
    clients[i].next_ms = 0;
    clients[i].chars = 0;
    clients[i].beeps = 0;
    active_clients++;

    printf("[СЕРВЕР] Клиент %d подключён (slot=%d fd=%d). Всего: %d\n",
           clients[i].id, i, new_fd, active_clients);
    fflush(stdout);

    if (arm_read(&clients[i]) == -1) {
      free_slot(&clients[i], "ошибка aio_read");
    }
  }
}

/* Обработка прочитанного байта. Возвращает 0, или -1 если клиента надо
   отключить. */
static int handle_byte(struct client *c, unsigned char ch) {
  if (c->mode == MODE_NONE) {
    if (ch == MODE_UPPER) {
      printf("[СЕРВЕР] Клиент %d: режим UPPER (верхний регистр)\n", c->id);
    } else if (ch == MODE_BEEP) {
      printf("[СЕРВЕР] Клиент %d: режим BEEP (сигнал на заглавные, "
             "1 символ/сек)\n",
             c->id);
    } else if (ch == MODE_LOWER) {
      printf("[СЕРВЕР] Клиент %d: режим LOWER (нижний регистр, "
             "1 символ/сек)\n",
             c->id);
    } else {
      printf("[СЕРВЕР] Клиент %d: неизвестный режим 0x%02X\n", c->id, ch);
      fflush(stdout);
      return -1;
    }
    fflush(stdout);
    c->mode = (char)ch;
    c->next_ms = now_ms();
    return 0;
  }

  if (c->mode == MODE_UPPER) {
    char up = (char)toupper(ch);
    write_all(STDOUT_FILENO, &up, 1);
    c->next_ms = now_ms(); /* без задержки */
    return 0;
  }

  process_char(c, ch);
  c->next_ms = now_ms() + CHAR_INTERVAL_MS;
  return 0;
}

int main(void) {
  int server_fd;
  int flags;
  int next_id = 1;
  struct sockaddr_un addr;
  struct sigaction sa;

  for (int i = 0; i < MAX_CLIENTS; i++) {
    clients[i].fd = -1;
    clients[i].active = 0;
  }

  memset(&sa, 0, sizeof(sa));
  sa.sa_handler = on_signal;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = 0;
  sigaction(SIGINT, &sa, NULL);
  sigaction(SIGTERM, &sa, NULL);
  signal(SIGPIPE, SIG_IGN);

  unlink(SOCKET_PATH);

  server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
  if (server_fd == -1) {
    perror("socket");
    exit(EXIT_FAILURE);
  }

  memset(&addr, 0, sizeof(addr));
  addr.sun_family = AF_UNIX;
  strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

  if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
    perror("bind");
    close(server_fd);
    exit(EXIT_FAILURE);
  }

  if (listen(server_fd, 5) == -1) {
    perror("listen");
    close(server_fd);
    unlink(SOCKET_PATH);
    exit(EXIT_FAILURE);
  }

  /* Неблокирующий только слушающий сокет — чтобы accept() не вис */
  flags = fcntl(server_fd, F_GETFL, 0);
  if (flags == -1 || fcntl(server_fd, F_SETFL, flags | O_NONBLOCK) == -1) {
    perror("fcntl");
    close(server_fd);
    unlink(SOCKET_PATH);
    exit(EXIT_FAILURE);
  }

  printf("[СЕРВЕР] AIO-сервер запущен на %s\n", SOCKET_PATH);
  printf("[СЕРВЕР] Ctrl+C для остановки.\n");
  fflush(stdout);

  while (keep_running) {
    accept_clients(server_fd, &next_id);

    for (int i = 0; i < MAX_CLIENTS; i++) {
      struct client *c = &clients[i];
      int err;
      ssize_t n;

      if (c->fd == -1) {
        continue;
      }

      /* Заявки нет: ставим, если подошло время следующего символа */
      if (!c->active) {
        if (now_ms() >= c->next_ms && arm_read(c) == -1) {
          free_slot(c, "ошибка aio_read");
        }
        continue;
      }

      err = aio_error(&c->cb);
      if (err == EINPROGRESS || err == EAGAIN) {
        continue; /* данные ещё не пришли */
      }

      n = aio_return(&c->cb); /* ровно один раз на заявку */
      c->active = 0;

      if (err == ECANCELED) {
        free_slot(c, "заявка отменена");
        continue;
      }
      if (err != 0) {
        fprintf(stderr, "[СЕРВЕР] Клиент %d: ошибка AIO: %s\n", c->id,
                strerror(err));
        free_slot(c, "ошибка");
        continue;
      }
      if (n <= 0) {
        free_slot(c, "EOF");
        continue;
      }

      if (handle_byte(c, (unsigned char)c->byte) == -1) {
        free_slot(c, "неверный режим");
        continue;
      }

      /* Если ждать не нужно (UPPER / только что пришёл режим) — сразу
         ставим следующую заявку */
      if (now_ms() >= c->next_ms && arm_read(c) == -1) {
        free_slot(c, "ошибка aio_read");
      }
    }

    sleep_ms(LOOP_PAUSE_MS);
  }

  printf("\n[СЕРВЕР] Завершение работы...\n");
  for (int i = 0; i < MAX_CLIENTS; i++) {
    if (clients[i].fd != -1) {
      if (clients[i].active) {
        aio_cancel(clients[i].fd, &clients[i].cb);
      }
      close(clients[i].fd);
      clients[i].fd = -1;
    }
  }
  close(server_fd);
  unlink(SOCKET_PATH);

  return EXIT_SUCCESS;
}
