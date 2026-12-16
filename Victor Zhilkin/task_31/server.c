/*
 * Задача 31: сервер на Unix domain socket с мультиплексированием через poll().
 *
 * Протокол: первый байт, присланный клиентом, — режим работы:
 *   'U' — базовое задание: весь текст переводится в ВЕРХНИЙ регистр;
 *   'B' — доп. задание (клиент 1): файл обрабатывается по 1 символу в секунду,
 *         на каждую заглавную букву сервер подаёт звуковой сигнал ('\a');
 *   'L' — доп. задание (клиент 2): файл обрабатывается по 1 символу в секунду,
 *         каждый символ переводится в нижний регистр.
 *
 * Ограничение "1 символ в секунду" делается без sleep(): у каждого клиента
 * есть время next_ms, раньше которого его сокет просто не попадает в массив
 * для poll(). Поэтому сервер никогда не блокируется на одном клиенте,
 * и символы разных клиентов обрабатываются вперемешку.
 */
#include <ctype.h>
#include <errno.h>
#include <poll.h>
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
#define BUFFER_SIZE 256
#define CHAR_INTERVAL_MS 1000 /* 1 символ в секунду */
#define POLL_TIMEOUT_MS 1000  /* для периодической проверки keep_running */

#define MODE_NONE 0
#define MODE_UPPER 'U'
#define MODE_BEEP 'B'
#define MODE_LOWER 'L'

struct client {
  int fd;            /* -1 — слот свободен */
  int id;            /* порядковый номер клиента */
  char mode;         /* MODE_NONE, пока не пришёл первый байт */
  long long next_ms; /* раньше этого момента символ не читаем */
  long chars;        /* сколько символов обработано */
  long beeps;        /* сколько сигналов подано */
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

static int is_slow_mode(char mode) {
  return mode == MODE_BEEP || mode == MODE_LOWER;
}

/* Наглядное представление символа: \n, \t, пробел и т.п. */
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

/* Обработка одного символа в режимах BEEP / LOWER. */
static void process_char(struct client *c, unsigned char ch) {
  char shown[8], lowered[8], line[160];
  int len;

  describe_char(ch, shown, sizeof(shown));
  c->chars++;

  if (c->mode == MODE_BEEP) {
    if (isupper(ch)) {
      c->beeps++;
      /* '\a' — символ BEL: терминал подаёт звуковой сигнал */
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

static void disconnect_client(struct client *c) {
  close(c->fd);
  c->fd = -1;
  active_clients--;

  if (is_slow_mode(c->mode)) {
    printf("[СЕРВЕР] Клиент %d отключился. Обработано символов: %ld", c->id,
           c->chars);
    if (c->mode == MODE_BEEP) {
      printf(", сигналов: %ld", c->beeps);
    }
    printf(". Осталось клиентов: %d\n", active_clients);
  } else {
    printf("[СЕРВЕР] Клиент %d отключился. Осталось клиентов: %d\n", c->id,
           active_clients);
  }
  fflush(stdout);
}

static void accept_client(int server_fd, int *next_id) {
  int client_fd = accept(server_fd, NULL, NULL);
  int i;

  if (client_fd == -1) {
    if (errno != EINTR) {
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
    close(client_fd);
    return;
  }

  clients[i].fd = client_fd;
  clients[i].id = (*next_id)++;
  clients[i].mode = MODE_NONE;
  clients[i].next_ms = 0;
  clients[i].chars = 0;
  clients[i].beeps = 0;
  active_clients++;

  printf("[СЕРВЕР] Новый клиент %d подключен (fd=%d). Всего: %d\n",
         clients[i].id, client_fd, active_clients);
  fflush(stdout);
}

static void handle_client(struct client *c) {
  char buffer[BUFFER_SIZE];
  char prefix[64];
  ssize_t n;

  if (c->mode == MODE_NONE) {
    /* Первый байт — режим */
    unsigned char mode;
    n = read(c->fd, &mode, 1);
    if (n < 0 && errno == EINTR) {
      return;
    }
    if (n <= 0) {
      disconnect_client(c);
      return;
    }
    if (mode == MODE_UPPER) {
      printf("[СЕРВЕР] Клиент %d: режим UPPER (перевод в верхний регистр)\n",
             c->id);
    } else if (mode == MODE_BEEP) {
      printf("[СЕРВЕР] Клиент %d: режим BEEP (сигнал на заглавные, "
             "1 символ/сек)\n",
             c->id);
    } else if (mode == MODE_LOWER) {
      printf("[СЕРВЕР] Клиент %d: режим LOWER (нижний регистр, "
             "1 символ/сек)\n",
             c->id);
    } else {
      printf("[СЕРВЕР] Клиент %d: неизвестный режим 0x%02X, отключаю.\n", c->id,
             mode);
      fflush(stdout);
      disconnect_client(c);
      return;
    }
    fflush(stdout);
    c->mode = (char)mode;
    c->next_ms = now_ms();
    return;
  }

  if (c->mode == MODE_UPPER) {
    /* Базовое задание: читаем сколько есть, переводим в верхний регистр */
    n = read(c->fd, buffer, sizeof(buffer));
    if (n < 0 && errno == EINTR) {
      return;
    }
    if (n <= 0) {
      disconnect_client(c);
      return;
    }
    for (ssize_t i = 0; i < n; i++) {
      buffer[i] = (char)toupper((unsigned char)buffer[i]);
    }
    snprintf(prefix, sizeof(prefix), "[Клиент %d]: ", c->id);
    write_all(STDOUT_FILENO, prefix, strlen(prefix));
    write_all(STDOUT_FILENO, buffer, (size_t)n);
    return;
  }

  /* Режимы BEEP / LOWER: ровно один символ, следующий — через секунду */
  {
    unsigned char ch;
    n = read(c->fd, &ch, 1);
    if (n < 0 && errno == EINTR) {
      return;
    }
    if (n <= 0) {
      disconnect_client(c);
      return;
    }
    process_char(c, ch);
    c->next_ms = now_ms() + CHAR_INTERVAL_MS;
  }
}

int main(void) {
  int server_fd;
  int next_id = 1;
  struct sockaddr_un addr;
  struct sigaction sa;
  struct pollfd pfds[MAX_CLIENTS + 1];
  int owner[MAX_CLIENTS + 1]; /* pfds[k] -> индекс в clients[] */

  for (int i = 0; i < MAX_CLIENTS; i++) {
    clients[i].fd = -1;
  }

  /* Без SA_RESTART: poll() прервётся по Ctrl+C с EINTR */
  memset(&sa, 0, sizeof(sa));
  sa.sa_handler = on_signal;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = 0;
  sigaction(SIGINT, &sa, NULL);
  sigaction(SIGTERM, &sa, NULL);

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

  printf("[СЕРВЕР] Запущен. Ожидание подключений на %s...\n", SOCKET_PATH);
  printf("[СЕРВЕР] Нажмите Ctrl+C для остановки.\n");
  fflush(stdout);

  while (keep_running) {
    int nfds = 0;
    int timeout = POLL_TIMEOUT_MS;
    long long now = now_ms();
    int ready;

    /* Каждую итерацию заново собираем массив для poll() */
    pfds[nfds].fd = server_fd;
    pfds[nfds].events = POLLIN;
    pfds[nfds].revents = 0;
    owner[nfds] = -1;
    nfds++;

    for (int i = 0; i < MAX_CLIENTS; i++) {
      if (clients[i].fd == -1) {
        continue;
      }
      if (is_slow_mode(clients[i].mode) && now < clients[i].next_ms) {
        /* Ещё рано читать следующий символ: не следим за сокетом,
           но просыпаемся к нужному моменту */
        long long wait = clients[i].next_ms - now;
        if (wait < timeout) {
          timeout = (int)wait;
        }
        continue;
      }
      pfds[nfds].fd = clients[i].fd;
      pfds[nfds].events = POLLIN;
      pfds[nfds].revents = 0;
      owner[nfds] = i;
      nfds++;
    }

    ready = poll(pfds, (nfds_t)nfds, timeout);
    if (ready < 0) {
      if (errno == EINTR) {
        continue;
      }
      perror("poll");
      break;
    }
    if (ready == 0) {
      continue; /* таймаут: пора обработать очередной символ или проверить флаг
                 */
    }

    if (pfds[0].revents & POLLIN) {
      accept_client(server_fd, &next_id);
    }

    for (int k = 1; k < nfds; k++) {
      if (pfds[k].revents & (POLLIN | POLLHUP | POLLERR)) {
        handle_client(&clients[owner[k]]);
      }
    }
  }

  printf("\n[СЕРВЕР] Завершение работы...\n");
  for (int i = 0; i < MAX_CLIENTS; i++) {
    if (clients[i].fd != -1) {
      close(clients[i].fd);
      clients[i].fd = -1;
    }
  }
  close(server_fd);
  unlink(SOCKET_PATH);

  return EXIT_SUCCESS;
}
