#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "./socket"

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

int main(void) {
  int sock_fd;
  struct sockaddr_un addr;
  const char *messages[] = {"Hello World!\n", "This is a Test Message!!!\n",
                            "Unix domain sockets are awesome.\n"};
  size_t num_messages = sizeof(messages) / sizeof(messages[0]);

  if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
    perror("signal");
    exit(EXIT_FAILURE);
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

  printf("Подключено к серверу. Отправка сообщений...\n");

  for (size_t i = 0; i < num_messages; i++) {
    printf("[CLIENT] Отправляю: %s", messages[i]);
    if (write_all(sock_fd, messages[i], strlen(messages[i])) == -1) {
      if (errno == EPIPE) {
        fprintf(
            stderr,
            "[CLIENT] Ошибка: сервер неожиданно закрыл соединение (EPIPE).\n");
      } else {
        perror("write");
      }
      close(sock_fd);
      exit(EXIT_FAILURE);
    }
  }

  printf("[CLIENT] Все сообщения отправлены. Закрытие соединения...\n");

  close(sock_fd);

  return EXIT_SUCCESS;
}
