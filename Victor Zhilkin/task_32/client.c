/*
 * Клиент для задач 31/32.
 *
 *   ./client [имя]        — базовое задание: шлёт 3 сообщения (режим 'U')
 *   ./client -b файл      — доп. задание, клиент 1: сервер сигналит на
 *                           каждую заглавную букву (1 символ/сек)
 *   ./client -l файл      — доп. задание, клиент 2: сервер переводит
 *                           символы в нижний регистр (1 символ/сек)
 *
 * Первым байтом клиент отправляет режим, дальше — данные.
 */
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
#define BUFFER_SIZE 256

#define MODE_UPPER 'U'
#define MODE_BEEP 'B'
#define MODE_LOWER 'L'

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

static void sleep_ms(long ms) {
  struct timespec ts;
  ts.tv_sec = ms / 1000;
  ts.tv_nsec = (ms % 1000) * 1000000L;
  while (nanosleep(&ts, &ts) == -1 && errno == EINTR) {
  }
}

static void report_write_error(void) {
  if (errno == EPIPE) {
    fprintf(stderr,
            "[CLIENT] Ошибка: сервер неожиданно закрыл соединение (EPIPE).\n");
  } else {
    perror("write");
  }
}

static void usage(const char *prog) {
  fprintf(stderr,
          "Использование:\n"
          "  %s [имя]       — базовое задание (перевод в верхний регистр)\n"
          "  %s -b файл     — сигнал на каждую заглавную букву, 1 символ/сек\n"
          "  %s -l файл     — перевод в нижний регистр, 1 символ/сек\n",
          prog, prog, prog);
}

/* Базовое задание: несколько сообщений с паузой */
static int send_messages(int sock_fd, const char *name) {
  const char *messages[] = {"hello from client\n", "this is a test message\n",
                            "asynchronous io is awesome\n"};
  size_t num_messages = sizeof(messages) / sizeof(messages[0]);
  char buf[BUFFER_SIZE];

  for (size_t i = 0; i < num_messages; i++) {
    int len = snprintf(buf, sizeof(buf), "[%s] %s", name, messages[i]);
    printf("[CLIENT] Отправляю: %s", buf);
    fflush(stdout);
    if (write_all(sock_fd, buf, (size_t)len) == -1) {
      report_write_error();
      return -1;
    }
    sleep_ms(500); /* чтобы было видно параллельную обработку */
  }
  return 0;
}

/* Доп. задание: отправить содержимое файла целиком */
static int send_file(int sock_fd, int file_fd) {
  char buf[BUFFER_SIZE];
  long total = 0;
  ssize_t n;

  while ((n = read(file_fd, buf, sizeof(buf))) != 0) {
    if (n < 0) {
      if (errno == EINTR) {
        continue;
      }
      perror("read file");
      return -1;
    }
    if (write_all(sock_fd, buf, (size_t)n) == -1) {
      report_write_error();
      return -1;
    }
    total += n;
  }

  printf("[CLIENT] Файл отправлен (%ld байт). Сервер обрабатывает его "
         "по 1 символу в секунду.\n",
         total);
  return 0;
}

int main(int argc, char *argv[]) {
  int sock_fd;
  int file_fd = -1;
  char mode = MODE_UPPER;
  const char *name = "client";
  struct sockaddr_un addr;
  int result;

  if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
    perror("signal");
    exit(EXIT_FAILURE);
  }

  if (argc >= 2 && (strcmp(argv[1], "-b") == 0 || strcmp(argv[1], "-l") == 0)) {
    if (argc < 3) {
      usage(argv[0]);
      exit(EXIT_FAILURE);
    }
    mode = (argv[1][1] == 'b') ? MODE_BEEP : MODE_LOWER;
    file_fd = open(argv[2], O_RDONLY);
    if (file_fd == -1) {
      perror(argv[2]);
      exit(EXIT_FAILURE);
    }
  } else if (argc >= 2) {
    if (argv[1][0] == '-') {
      usage(argv[0]);
      exit(EXIT_FAILURE);
    }
    name = argv[1];
  }

  sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);
  if (sock_fd == -1) {
    perror("socket");
    exit(EXIT_FAILURE);
  }

  memset(&addr, 0, sizeof(addr));
  addr.sun_family = AF_UNIX;
  strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

  if (connect(sock_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
    perror("connect");
    close(sock_fd);
    exit(EXIT_FAILURE);
  }

  printf("[CLIENT] Подключено к серверу (режим %c).\n", mode);

  /* Первый байт — режим */
  if (write_all(sock_fd, &mode, 1) == -1) {
    report_write_error();
    close(sock_fd);
    exit(EXIT_FAILURE);
  }

  if (file_fd != -1) {
    result = send_file(sock_fd, file_fd);
    close(file_fd);
  } else {
    result = send_messages(sock_fd, name);
  }

  printf("[CLIENT] Закрытие соединения...\n");
  close(sock_fd);

  return result == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
