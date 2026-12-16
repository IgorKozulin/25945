#define _POSIX_C_SOURCE 200809L

#include <aio.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#define SOCKET_PATH "./socket"
#define MAX_CLIENTS 100

struct client {
    int fd;
    struct aiocb request;
    char byte;
    int active;
};

static volatile sig_atomic_t keepRunning = 1;

void stopServer(int signalNumber)
{
    (void)signalNumber;
    keepRunning = 0;
}

int startRead(struct client *currentClient)
{
    memset(&currentClient->request, 0, sizeof(currentClient->request));
    currentClient->request.aio_fildes = currentClient->fd;
    currentClient->request.aio_buf = &currentClient->byte;
    currentClient->request.aio_nbytes = 1;
    currentClient->request.aio_offset = 0;
    currentClient->request.aio_sigevent.sigev_notify = SIGEV_NONE;

    if (aio_read(&currentClient->request) == -1) {
        if (errno == EAGAIN || errno == EINPROGRESS) {
            currentClient->active = 1;
            return 0;
        }

        return -1;
    }

    currentClient->active = 1;
    return 0;
}

void closeClient(struct client *currentClient)
{
    if (currentClient->fd != -1) {
        close(currentClient->fd);
        currentClient->fd = -1;
    }

    currentClient->active = 0;
}

int main(void)
{
    struct sockaddr_un address;
    struct client clients[MAX_CLIENTS];
    struct timespec pauseTime = {0, 10000000};
    int serverFd;

    signal(SIGINT, stopServer);
    signal(SIGTERM, stopServer);
    unlink(SOCKET_PATH);

    serverFd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (serverFd == -1) {
        perror("socket");
        return 1;
    }

    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    snprintf(address.sun_path, sizeof(address.sun_path), "%s", SOCKET_PATH);

    if (bind(serverFd, (struct sockaddr *)&address, sizeof(address)) == -1) {
        perror("bind");
        close(serverFd);
        unlink(SOCKET_PATH);
        return 1;
    }

    if (listen(serverFd, 16) == -1) {
        perror("listen");
        close(serverFd);
        unlink(SOCKET_PATH);
        return 1;
    }

    int serverFlags = fcntl(serverFd, F_GETFL);
    if (serverFlags == -1 || fcntl(serverFd, F_SETFL, serverFlags | O_NONBLOCK) == -1) {
        perror("fcntl");
        close(serverFd);
        unlink(SOCKET_PATH);
        return 1;
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        clients[i].fd = -1;
        clients[i].active = 0;
    }

    printf("[SERVER] POSIX AIO server is ready. Press Ctrl+C to stop.\n");

    while (keepRunning) {
        int clientFd = accept(serverFd, NULL, NULL);

        if (clientFd >= 0) {
            int slot;

            for (slot = 0; slot < MAX_CLIENTS; slot++) {
                if (clients[slot].fd == -1) {
                    break;
                }
            }

            if (slot == MAX_CLIENTS) {
                fprintf(stderr, "[SERVER] Too many clients.\n");
                close(clientFd);
            }
            else {
                int clientFlags = fcntl(clientFd, F_GETFL);
                if (clientFlags == -1 ||
                    fcntl(clientFd, F_SETFL, clientFlags & ~O_NONBLOCK) == -1) {
                    perror("fcntl client");
                    close(clientFd);
                }
                else {
                    clients[slot].fd = clientFd;
                    if (startRead(&clients[slot]) == -1) {
                        perror("aio_read");
                        closeClient(&clients[slot]);
                    }
                    else {
                        printf("[SERVER] Client connected (slot=%d).\n", slot);
                    }
                }
            }
        }
        else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
            perror("accept");
        }

        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].fd == -1 || !clients[i].active) {
                continue;
            }

            int requestStatus = aio_error(&clients[i].request);
            if (requestStatus == EINPROGRESS || requestStatus == EAGAIN) {
                continue;
            }

            ssize_t bytesRead = aio_return(&clients[i].request);
            clients[i].active = 0;

            if (requestStatus != 0 || bytesRead <= 0) {
                if (requestStatus != 0 && requestStatus != ECANCELED) {
                    fprintf(stderr, "aio_read: %s\n", strerror(requestStatus));
                }

                printf("[SERVER] Client disconnected.\n");
                closeClient(&clients[i]);
                continue;
            }

            clients[i].byte = (char)toupper((unsigned char)clients[i].byte);
            if (write(STDOUT_FILENO, &clients[i].byte, 1) == -1) {
                perror("write");
                closeClient(&clients[i]);
                continue;
            }

            if (startRead(&clients[i]) == -1) {
                perror("aio_read");
                closeClient(&clients[i]);
            }
        }

        nanosleep(&pauseTime, NULL);
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].fd != -1) {
            if (clients[i].active) {
                aio_cancel(clients[i].fd, &clients[i].request);
                shutdown(clients[i].fd, SHUT_RDWR);

                while (aio_error(&clients[i].request) == EINPROGRESS) {
                    const struct aiocb *requests[] = {&clients[i].request};
                    aio_suspend(requests, 1, NULL);
                }

                aio_return(&clients[i].request);
            }

            closeClient(&clients[i]);
        }
    }

    close(serverFd);
    unlink(SOCKET_PATH);
    return 0;
}
