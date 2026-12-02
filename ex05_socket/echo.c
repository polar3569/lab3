#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

enum { PORT = 5050, BUFFER_SIZE = 256 };

static void fail(const char *message)
{
    perror(message);
    exit(EXIT_FAILURE);
}

static int tcp_socket(void)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1)
        fail("socket");
    return fd;
}

static void send_all(int fd, const char *data, size_t length)
{
    while (length > 0) {
        ssize_t n = send(fd, data, length, MSG_NOSIGNAL);
        if (n == -1 && errno == EINTR)
            continue;
        if (n <= 0) {
            if (n == 0)
                errno = EIO;
            fail("send");
        }
        data += n;
        length -= (size_t)n;
    }
}

static ssize_t receive(int fd, char *buffer, size_t size)
{
    ssize_t n;
    do {
        n = recv(fd, buffer, size, 0);
    } while (n == -1 && errno == EINTR);
    if (n == -1)
        fail("recv");
    return n;
}

static int run_server(const struct sockaddr_in *address)
{
    int listener = tcp_socket();
    int reuse = 1;

    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR,
                   &reuse, sizeof reuse) == -1)
        fail("setsockopt");
    if (bind(listener, (const struct sockaddr *)address,
             sizeof *address) == -1)
        fail("bind");
    if (listen(listener, 1) == -1)
        fail("listen");

    printf("[서버] 127.0.0.1:%d에서 연결 대기\n", PORT);
    fflush(stdout);

    int peer = accept(listener, NULL, NULL);
    if (peer == -1)
        fail("accept");
    puts("[서버] 클라이언트 연결 수락");

    char buffer[BUFFER_SIZE];
    size_t total = 0;
    ssize_t n;

    fputs("[서버] 수신 내용: ", stdout);
    while ((n = receive(peer, buffer, sizeof buffer)) > 0) {
        fwrite(buffer, 1, (size_t)n, stdout);
        send_all(peer, buffer, (size_t)n);
        total += (size_t)n;
    }
    printf("\n[서버] Echo 전송 완료: %zu바이트\n", total);

    close(peer);
    close(listener);
    puts("[서버] 연결 종료");
    return EXIT_SUCCESS;
}

static int run_client(const struct sockaddr_in *address, const char *message)
{
    size_t length = strlen(message);
    char reply[BUFFER_SIZE];

    if (length == 0 || length >= sizeof reply) {
        fputs("메시지는 1~255바이트로 입력하세요.\n", stderr);
        return EXIT_FAILURE;
    }

    int fd = tcp_socket();
    if (connect(fd, (const struct sockaddr *)address,
                sizeof *address) == -1)
        fail("connect");

    puts("[클라이언트] 서버 연결 완료");
    printf("[클라이언트] 보낸 내용: %s\n", message);
    send_all(fd, message, length);
    if (shutdown(fd, SHUT_WR) == -1)
        fail("shutdown");

    size_t used = 0;
    while (used < sizeof reply - 1) {
        ssize_t n = receive(fd, reply + used, sizeof reply - 1 - used);
        if (n == 0)
            break;
        used += (size_t)n;
    }
    reply[used] = '\0';
    close(fd);

    printf("[클라이언트] 받은 내용: %s\n", reply);
    int same = used == length && memcmp(message, reply, length) == 0;
    puts(same ? "[클라이언트] 검증 성공: 보낸 내용과 받은 내용이 같습니다."
              : "[클라이언트] 검증 실패: 보낸 내용과 받은 내용이 다릅니다.");
    return same ? EXIT_SUCCESS : EXIT_FAILURE;
}

int main(int argc, char **argv)
{
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_port = htons(PORT),
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK)
    };

    if (argc == 2 && strcmp(argv[1], "server") == 0)
        return run_server(&address);
    if (argc == 3 && strcmp(argv[1], "client") == 0)
        return run_client(&address, argv[2]);

    fprintf(stderr, "사용법: %s server 또는 %s client \"메시지\"\n",
            argv[0], argv[0]);
    return EXIT_FAILURE;
}
