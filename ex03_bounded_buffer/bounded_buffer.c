#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { CAPACITY = 3, WORKERS = 2, PER_PRODUCER = 6,
       TOTAL = WORKERS * PER_PRODUCER };

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t not_empty = PTHREAD_COND_INITIALIZER;
static pthread_cond_t not_full = PTHREAD_COND_INITIALIZER;

static int buffer[CAPACITY];
static int head, tail, count;
static int produced, consumed, finished;
static int seen[TOTAL + 1];

static void check(int status, const char *function)
{
    if (status != 0) {
        fprintf(stderr, "%s: %s\n", function, strerror(status));
        exit(EXIT_FAILURE);
    }
}

static void pause_ms(long ms)
{
    struct timespec delay = { .tv_sec = ms / 1000,
                              .tv_nsec = (ms % 1000) * 1000000L };
    while (nanosleep(&delay, &delay) == -1 && errno == EINTR) {
    }
}

static void *producer(void *arg)
{
    int id = *(int *)arg;

    for (int i = 1; i <= PER_PRODUCER; i++) {
        int item = (id - 1) * PER_PRODUCER + i;

        check(pthread_mutex_lock(&mutex), "pthread_mutex_lock");
        while (count == CAPACITY) {
            printf("[생산자 %d] 버퍼가 가득 차서 대기\n", id);
            check(pthread_cond_wait(&not_full, &mutex), "pthread_cond_wait");
        }

        buffer[tail] = item;
        tail = (tail + 1) % CAPACITY;
        count++;
        produced++;
        printf("[생산자 %d] %2d 생산 | 버퍼 %d/%d\n",
               id, item, count, CAPACITY);

        check(pthread_cond_signal(&not_empty), "pthread_cond_signal");
        check(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");
    }
    return NULL;
}

static void *consumer(void *arg)
{
    int id = *(int *)arg;

    for (;;) {
        check(pthread_mutex_lock(&mutex), "pthread_mutex_lock");
        while (count == 0 && !finished) {
            printf("[소비자 %d] 버퍼가 비어서 대기\n", id);
            check(pthread_cond_wait(&not_empty, &mutex), "pthread_cond_wait");
        }

        if (count == 0 && finished) {
            check(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");
            return NULL;
        }

        int item = buffer[head];
        head = (head + 1) % CAPACITY;
        count--;
        consumed++;
        seen[item]++;
        printf("[소비자 %d] %2d 소비 | 버퍼 %d/%d\n",
               id, item, count, CAPACITY);

        check(pthread_cond_signal(&not_full), "pthread_cond_signal");
        check(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");
        pause_ms(120);
    }
}

int main(void)
{
    pthread_t producers[WORKERS], consumers[WORKERS];
    int ids[WORKERS] = { 1, 2 };

    puts("실습 3: 제한 버퍼 (생산자 2명, 소비자 2명, 버퍼 3칸)");
    for (int i = 0; i < WORKERS; i++) {
        check(pthread_create(&consumers[i], NULL, consumer, &ids[i]),
              "pthread_create");
    }
    pause_ms(100);

    for (int i = 0; i < WORKERS; i++) {
        check(pthread_create(&producers[i], NULL, producer, &ids[i]),
              "pthread_create");
    }
    for (int i = 0; i < WORKERS; i++) {
        check(pthread_join(producers[i], NULL), "pthread_join");
    }

    check(pthread_mutex_lock(&mutex), "pthread_mutex_lock");
    finished = 1;
    check(pthread_cond_broadcast(&not_empty), "pthread_cond_broadcast");
    check(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");

    for (int i = 0; i < WORKERS; i++) {
        check(pthread_join(consumers[i], NULL), "pthread_join");
    }

    int ok = produced == TOTAL && consumed == TOTAL && count == 0;
    for (int item = 1; item <= TOTAL; item++) {
        if (seen[item] != 1) {
            ok = 0;
        }
    }

    check(pthread_cond_destroy(&not_empty), "pthread_cond_destroy");
    check(pthread_cond_destroy(&not_full), "pthread_cond_destroy");
    check(pthread_mutex_destroy(&mutex), "pthread_mutex_destroy");

    printf("최종 결과: 생산 %d개, 소비 %d개, 버퍼에 남은 항목 %d개\n",
           produced, consumed, count);
    puts(ok ? "검증 성공: 모든 항목을 중복·누락 없이 한 번씩 소비했습니다."
            : "검증 실패");
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
