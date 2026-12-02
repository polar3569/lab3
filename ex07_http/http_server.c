#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

enum { PORT = 8070, MAX_BODY = 4096 };

static void die(const char *name)
{
    perror(name);
    exit(EXIT_FAILURE);
}

static void send_all(int fd, const char *data, size_t size)
{
    while (size > 0) {
        ssize_t n = send(fd, data, size, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return;
        data += n;
        size -= (size_t)n;
    }
}

static void reply(int fd, const char *status, const char *body, size_t size)
{
    char header[256];
    int n = snprintf(header, sizeof header,
                     "HTTP/1.0 %s\r\n"
                     "Content-Type: text/plain; charset=utf-8\r\n"
                     "Content-Length: %zu\r\n"
                     "Connection: close\r\n\r\n", status, size);

    send_all(fd, header, (size_t)n);
    send_all(fd, body, size);
    printf("[서버] 응답: %s\n", status);
}

static void text_reply(int fd, const char *status, const char *body)
{
    reply(fd, status, body, strlen(body));
}

static void run_cgi(int fd)
{
    int output[2];
    if (pipe(output) == -1) {
        text_reply(fd, "500 Internal Server Error", "pipe failed\n");
        return;
    }

    pid_t pid = fork();
    if (pid == -1) {
        close(output[0]);
        close(output[1]);
        text_reply(fd, "500 Internal Server Error", "fork failed\n");
        return;
    }

    if (pid == 0) {
        close(output[0]);
        if (dup2(output[1], STDOUT_FILENO) == -1)
            _exit(126);
        close(output[1]);
        if (setenv("REQUEST_METHOD", "GET", 1) == -1)
            _exit(126);
        execl("./hello_cgi", "hello_cgi", (char *)NULL);
        _exit(127);
    }

    close(output[1]);
    char result[1024];
    size_t used = 0;
    while (used < sizeof result - 1) {
        ssize_t n = read(output[0], result + used, sizeof result - 1 - used);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            break;
        used += (size_t)n;
    }
    close(output[0]);
    result[used] = '\0';

    int status;
    pid_t waited;
    do {
        waited = waitpid(pid, &status, 0);
    } while (waited == -1 && errno == EINTR);

    const char prefix[] = "Content-Type: text/plain; charset=utf-8\r\n\r\n";
    if (waited != pid || !WIFEXITED(status) || WEXITSTATUS(status) != 0 ||
        used == sizeof result - 1 ||
        strncmp(result, prefix, sizeof prefix - 1) != 0) {
        text_reply(fd, "502 Bad Gateway", "CGI failed\n");
        return;
    }

    puts("[서버] hello_cgi 실행 완료");
    reply(fd, "200 OK", result + sizeof prefix - 1,
          used - (sizeof prefix - 1));
}

static void handle_request(int fd, FILE *input)
{
    char line[1024], method[16], path[256], version[16], extra;
    char body[MAX_BODY];
    size_t length = 0;
    int has_length = 0, header_done = 0;

    if (!fgets(line, sizeof line, input) || !strchr(line, '\n') ||
        sscanf(line, "%15s %255s %15s %c", method, path, version, &extra) != 3 ||
        (strcmp(version, "HTTP/1.0") != 0 && strcmp(version, "HTTP/1.1") != 0))
        goto bad_request;

    for (int i = 0; i < 32; i++) {
        if (!fgets(line, sizeof line, input) || !strchr(line, '\n'))
            goto bad_request;
        if (strcmp(line, "\r\n") == 0) {
            header_done = 1;
            break;
        }
        if (strncasecmp(line, "Transfer-Encoding:", 18) == 0)
            goto bad_request;
        if (strncasecmp(line, "Content-Length:", 15) == 0) {
            const char *p = line + 15;
            p += strspn(p, " \t");
            if (has_length || *p < '0' || *p > '9')
                goto bad_request;

            char *end;
            unsigned long value = strtoul(p, &end, 10);
            end += strspn(end, " \t");
            if (strcmp(end, "\r\n") != 0)
                goto bad_request;
            if (value > MAX_BODY) {
                text_reply(fd, "413 Payload Too Large", "Body too large\n");
                return;
            }
            length = (size_t)value;
            has_length = 1;
        }
    }
    if (!header_done)
        goto bad_request;

    printf("[서버] 요청: %s %s\n", method, path);

    if (strcmp(method, "GET") == 0 && strcmp(path, "/") == 0) {
        text_reply(fd, "200 OK", "Hello from Lab3 HTTP server\n");
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/echo") == 0) {
        if (!has_length) {
            text_reply(fd, "411 Length Required", "Content-Length required\n");
            return;
        }
        if (fread(body, 1, length, input) != length)
            goto bad_request;
        printf("[서버] POST 본문: %zu바이트\n", length);
        reply(fd, "200 OK", body, length);
    } else if (strcmp(method, "GET") == 0 &&
               strcmp(path, "/cgi-bin/hello") == 0) {
        run_cgi(fd);
    } else {
        text_reply(fd, "404 Not Found", "Not found\n");
    }
    return;

bad_request:
    text_reply(fd, "400 Bad Request", "Bad request\n");
}

int main(void)
{
    int listener = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (listener == -1)
        die("socket");

    int reuse = 1;
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_port = htons(PORT),
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK)
    };

    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse) == -1)
        die("setsockopt");
    if (bind(listener, (const struct sockaddr *)&address, sizeof address) == -1)
        die("bind");
    if (listen(listener, 8) == -1)
        die("listen");

    setvbuf(stdout, NULL, _IOLBF, 0);
    printf("[서버] http://127.0.0.1:%d 연결 대기\n", PORT);

    for (;;) {
        int fd = accept4(listener, NULL, NULL, SOCK_CLOEXEC);
        if (fd == -1) {
            if (errno == EINTR)
                continue;
            die("accept");
        }

        struct timeval timeout = { .tv_sec = 5, .tv_usec = 0 };
        if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO,
                       &timeout, sizeof timeout) == -1) {
            perror("setsockopt");
            close(fd);
            continue;
        }

        FILE *input = fdopen(fd, "r");
        if (!input) {
            perror("fdopen");
            close(fd);
            continue;
        }
        handle_request(fd, input);
        fclose(input);
    }
}
