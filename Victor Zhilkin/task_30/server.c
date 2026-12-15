#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "./socket"
#define BUFFER_SIZE 256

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
  int server_fd, client_fd;
  struct sockaddr_un addr;
  char buffer[BUFFER_SIZE];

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

  printf("Сервер запущен. Ожидание подключений на %s...\n", SOCKET_PATH);
  fflush(stdout);

  client_fd = accept(server_fd, NULL, NULL);
  if (client_fd == -1) {
    perror("accept");
    close(server_fd);
    unlink(SOCKET_PATH);
    exit(EXIT_FAILURE);
  }

  printf("Клиент подключился!\n");
  fflush(stdout);

  while (1) {
    ssize_t bytes_read = read(client_fd, buffer, sizeof(buffer));
    if (bytes_read < 0) {
      if (errno == EINTR) {
        continue;
      }
      perror("read");
      break;
    }
    if (bytes_read == 0) {
      break;
    }

    for (ssize_t i = 0; i < bytes_read; i++) {
      buffer[i] = (char)toupper((unsigned char)buffer[i]);
    }

    if (write_all(STDOUT_FILENO, buffer, (size_t)bytes_read) == -1) {
      perror("write to stdout");
      break;
    }
  }

  printf("Клиент отключился. Завершение работы сервера.\n");

  close(client_fd);
  close(server_fd);
  unlink(SOCKET_PATH);

  return EXIT_SUCCESS;
}
