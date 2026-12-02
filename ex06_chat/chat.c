#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

enum { PORT = 6060, MAX_CLIENTS = 8, LINE_SIZE = 256 };

struct client {
    int fd, id;
    size_t used;
    char line[LINE_SIZE];
};

static void fail(const char *name)
{
    perror(name);
    exit(EXIT_FAILURE);
}

static int send_all(int fd, const char *data, size_t size, int flags)
{
    while (size > 0) {
        ssize_t n = send(fd, data, size, flags | MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return -1;
        data += n;
        size -= (size_t)n;
    }
    return 0;
}

static void disconnect_client(struct client *c)
{
    printf("[서버] 클라이언트 %d 연결 종료\n", c->id);
    close(c->fd);
    c->fd = -1;
}

static void relay_messages(struct client clients[], int sender)
{
    struct client *c = &clients[sender];
    char input[LINE_SIZE];

    ssize_t n = recv(c->fd, input, sizeof input, 0);
    if (n < 0 && errno == EINTR)
        return;
    if (n <= 0) {
        disconnect_client(c);
        return;
    }

    for (ssize_t i = 0; i < n; i++) {
        if (input[i] != '\n') {
            if (c->used == sizeof c->line - 1) {
                puts("[서버] 메시지 길이 제한 초과");
                disconnect_client(c);
                return;
            }
            c->line[c->used++] = input[i];
            continue;
        }

        c->line[c->used] = '\0';
        c->used = 0;

        char message[LINE_SIZE + 40];
        int length = snprintf(message, sizeof message,
                              "[클라이언트 %d] %s\n", c->id, c->line);
        fputs(message, stdout);

        for (int j = 0; j < MAX_CLIENTS; j++) {
            if (j == sender || clients[j].fd == -1)
                continue;
            if (send_all(clients[j].fd, message, (size_t)length,
                         MSG_DONTWAIT) == -1)
                disconnect_client(&clients[j]);
        }
    }
}

static void run_server(int listener, const struct sockaddr_in *address)
{
    struct client clients[MAX_CLIENTS] = {0};
    int next_id = 1;
    int reuse = 1;

    for (int i = 0; i < MAX_CLIENTS; i++)
        clients[i].fd = -1;

    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR,
                   &reuse, sizeof reuse) == -1)
        fail("setsockopt");
    if (bind(listener, (const struct sockaddr *)address,
             sizeof *address) == -1)
        fail("bind");
    if (listen(listener, MAX_CLIENTS) == -1)
        fail("listen");

    printf("[서버] 127.0.0.1:%d에서 연결 대기\n", PORT);
    for (;;) {
        fd_set ready;
        FD_ZERO(&ready);
        FD_SET(listener, &ready);
        int max_fd = listener;

        for (int i = 0; i < MAX_CLIENTS; i++) {
            int fd = clients[i].fd;
            if (fd != -1) {
                FD_SET(fd, &ready);
                if (fd > max_fd)
                    max_fd = fd;
            }
        }

        if (select(max_fd + 1, &ready, NULL, NULL, NULL) == -1) {
            if (errno == EINTR)
                continue;
            fail("select");
        }

        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].fd != -1 && FD_ISSET(clients[i].fd, &ready))
                relay_messages(clients, i);
        }

        if (FD_ISSET(listener, &ready)) {
            int fd = accept(listener, NULL, NULL);
            if (fd == -1) {
                if (errno == EINTR)
                    continue;
                fail("accept");
            }

            int i = 0;
            while (i < MAX_CLIENTS && clients[i].fd != -1)
                i++;

            if (i == MAX_CLIENTS || fd >= FD_SETSIZE) {
                puts("[서버] 새 연결을 받을 수 없습니다.");
                close(fd);
            } else {
                clients[i] = (struct client){ .fd = fd, .id = next_id++ };
                printf("[서버] 클라이언트 %d 연결\n", clients[i].id);
            }
        }
    }
}

static void run_client(int fd, const struct sockaddr_in *address)
{
    if (connect(fd, (const struct sockaddr *)address,
                sizeof *address) == -1)
        fail("connect");

    puts("서버 연결 완료. 메시지를 입력하세요. 종료: /quit");
    for (;;) {
        fd_set ready;
        FD_ZERO(&ready);
        FD_SET(STDIN_FILENO, &ready);
        FD_SET(fd, &ready);

        if (select(fd + 1, &ready, NULL, NULL, NULL) == -1) {
            if (errno == EINTR)
                continue;
            fail("select");
        }

        if (FD_ISSET(fd, &ready)) {
            char received[LINE_SIZE + 40];
            ssize_t n = recv(fd, received, sizeof received, 0);
            if (n < 0 && errno == EINTR)
                continue;
            if (n < 0)
                fail("recv");
            if (n == 0)
                break;
            fwrite(received, 1, (size_t)n, stdout);
            fflush(stdout);
        }

        if (FD_ISSET(STDIN_FILENO, &ready)) {
            char line[LINE_SIZE + 1];
            if (fgets(line, sizeof line, stdin) == NULL ||
                strcmp(line, "/quit\n") == 0)
                break;

            if (strchr(line, '\n') == NULL) {
                int ch;
                while ((ch = getchar()) != '\n' && ch != EOF) {
                }
                puts("메시지는 줄바꿈을 제외하고 255바이트 이하여야 합니다.");
                continue;
            }

            if (send_all(fd, line, strlen(line), 0) == -1)
                fail("send");
        }
    }

    close(fd);
    puts("채팅 연결 종료");
}

int main(int argc, char **argv)
{
    if (argc != 2 || (strcmp(argv[1], "server") != 0 &&
                      strcmp(argv[1], "client") != 0)) {
        fprintf(stderr, "사용법: %s server 또는 %s client\n", argv[0], argv[0]);
        return EXIT_FAILURE;
    }

    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_port = htons(PORT),
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK)
    };

    setvbuf(stdin, NULL, _IONBF, 0);
    setvbuf(stdout, NULL, _IOLBF, 0);
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1)
        fail("socket");
    if (fd >= FD_SETSIZE) {
        fputs("select로 처리할 수 없는 소켓 번호입니다.\n", stderr);
        close(fd);
        return EXIT_FAILURE;
    }

    if (strcmp(argv[1], "server") == 0)
        run_server(fd, &address);
    else
        run_client(fd, &address);

    return EXIT_SUCCESS;
}
