#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct task {
    int n;
    int sum;
};

static void check(int status, const char *function)
{
    if (status != 0) {
        fprintf(stderr, "%s: %s\n", function, strerror(status));
        exit(EXIT_FAILURE);
    }
}

static void *calculate_sum(void *arg)
{
    struct task *task = arg;

    printf("[작업 쓰레드] 전달받은 값: %d\n", task->n);
    for (int i = 1; i <= task->n; i++) {
        task->sum += i;
    }
    printf("[작업 쓰레드] 계산 완료: %d\n", task->sum);

    return &task->sum;
}

int main(void)
{
    pthread_t worker;
    pthread_attr_t attr;
    struct task input = { .n = 5, .sum = 0 };
    void *result = NULL;

    puts("실습 2: POSIX 쓰레드 관련 함수");
    check(pthread_attr_init(&attr), "pthread_attr_init");
    check(pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_JOINABLE),
          "pthread_attr_setdetachstate");

    puts("[메인 쓰레드] 종료를 기다릴 수 있는 작업 쓰레드 생성");
    int status = pthread_create(&worker, &attr, calculate_sum, &input);
    int attr_status = pthread_attr_destroy(&attr);
    check(status, "pthread_create");

    check(pthread_join(worker, &result), "pthread_join");
    check(attr_status, "pthread_attr_destroy");

    printf("[메인 쓰레드] 작업 쓰레드 종료 확인\n");
    printf("[메인 쓰레드] 반환값으로 확인한 합계: %d\n", *(int *)result);
    return EXIT_SUCCESS;
}
