#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { PARENT = 0, CHILD = 1, ROUNDS = 3 };

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static int turn = PARENT;
static struct timespec start;

static void check(int rc, const char *function)
{
    if (rc != 0) {
        fprintf(stderr, "%s: %s\n", function, strerror(rc));
        exit(EXIT_FAILURE);
    }
}

static void wait_one_second(void)
{
    struct timespec remaining = { .tv_sec = 1, .tv_nsec = 0 };

    while (nanosleep(&remaining, &remaining) == -1) {
        if (errno != EINTR) {
            perror("nanosleep");
            exit(EXIT_FAILURE);
        }
    }
}

static double elapsed_seconds(void)
{
    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) == -1) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }

    return (double)(now.tv_sec - start.tv_sec)
         + (now.tv_nsec - start.tv_nsec) / 1000000000.0;
}

static void print_turns(int role, const char *message)
{
    for (int i = 0; i < ROUNDS; i++) {
        check(pthread_mutex_lock(&mutex), "pthread_mutex_lock");
        while (turn != role) {
            check(pthread_cond_wait(&changed, &mutex), "pthread_cond_wait");
        }

        printf("[%4.1f초] %s\n", elapsed_seconds(), message);
        fflush(stdout);
        check(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");

        /* 마지막 출력 뒤에는 넘겨줄 차례가 없다. */
        if (role == CHILD && i == ROUNDS - 1) {
            break;
        }

        /* 뮤텍스를 풀고, 현재 차례는 유지한 채 1초 기다린다. */
        wait_one_second();

        check(pthread_mutex_lock(&mutex), "pthread_mutex_lock");
        turn = 1 - role;
        check(pthread_cond_signal(&changed), "pthread_cond_signal");
        check(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");
    }
}

static void *child_main(void *arg)
{
    (void)arg;
    print_turns(CHILD, "hello parent");
    return NULL;
}

int main(void)
{
    pthread_t child;

    puts("실습 4: 부모·자식 쓰레드 교대 출력");
    if (clock_gettime(CLOCK_MONOTONIC, &start) == -1) {
        perror("clock_gettime");
        return EXIT_FAILURE;
    }

    check(pthread_create(&child, NULL, child_main, NULL), "pthread_create");
    print_turns(PARENT, "hello child");
    check(pthread_join(child, NULL), "pthread_join");

    check(pthread_cond_destroy(&changed), "pthread_cond_destroy");
    check(pthread_mutex_destroy(&mutex), "pthread_mutex_destroy");
    puts("종료: 자식 쓰레드 회수 및 동기화 자원 정리 완료");
    return EXIT_SUCCESS;
}
