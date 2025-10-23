#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <math.h>

typedef struct {
    int idx;        // 어느 x[i]인지 식별
    double value;   // 계산 결과 sin(x[i]) 근사값
} result_msg;

// 순차 예시를 그대로 살린 sin(x) 테일러 급수(항 수: terms)
static double sin_taylor(double x, int terms) {
    // 순차 예시와 동일한 갱신 방식:
    // value = x + Σ_{j=1..terms} [ sign * numer / denom ]
    // numer: x^3부터 시작해서 매번 x^2 곱
    // denom: 3!부터 시작해서 매번 (2j+2)(2j+3) 곱
    double value = x;
    double numer = x * x * x;     // x^3
    double denom = 6.0;           // 3! = 6
    int sign = -1;                // -, +, -, ...

    for (int j = 1; j <= terms; j++) {
        value += (double)sign * (numer / denom);
        numer *= (x * x);                       // 다음 홀수 지수로
        denom *= (2.0*(double)j + 2.0) * (2.0*(double)j + 3.0);
        sign *= -1;
    }
    return value;
}

int main(int argc, char *argv[]) {
    // 사용법: ./taylor_sin_mproc [terms]
    int terms = (argc >= 2) ? atoi(argv[1]) : 10;

    // 예시 입력(원하면 여기 배열만 바꾸면 됨)
    double x[] = { M_PI/6, M_PI/4, M_PI/3, 1.0, 2.0 };
    const int N = (int)(sizeof(x)/sizeof(x[0]));

    // 파이프 배열 준비: 각 자식당 하나의 파이프(부모<-자식)
    int pipes[N][2];

    for (int i = 0; i < N; i++) {
        if (pipe(pipes[i]) == -1) {
            perror("pipe");
            return 1;
        }

        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            return 1;
        }
        if (pid == 0) {
            // --- 자식 ---
            // 부모가 읽을 거라 자식은 읽기단 닫고 쓰기만 사용
            close(pipes[i][0]);

            result_msg msg;
            msg.idx = i;
            msg.value = sin_taylor(x[i], terms); // 순차 예시 로직 그대로

            // 결과 전송
            if (write(pipes[i][1], &msg, sizeof(msg)) != sizeof(msg)) {
                perror("write");
                // 실패해도 그냥 종료
            }
            close(pipes[i][1]);
            _exit(0);
        } else {
            // --- 부모 ---
            // 부모는 쓰기단 닫고 읽기만 유지
            close(pipes[i][1]);
        }
    }

    // 부모: 자식들 결과 수집
    result_msg results[N];
    for (int i = 0; i < N; i++) {
        // 읽기
        if (read(pipes[i][0], &results[i], sizeof(results[i])) != sizeof(results[i])) {
            perror("read");
            // 실패시 기본값
            results[i].idx = i;
            results[i].value = NAN;
        }
        close(pipes[i][0]);
        wait(NULL); // 자식 종료 수집 (간단히 N번)
    }

    // 출력
    printf("terms = %d\n", terms);
    for (int i = 0; i < N; i++) {
        int k = results[i].idx;
        double approx = results[i].value;
        printf("x[%d]=%.10f  sin_taylor≈ %.12f  (libm sin= %.12f, err= %.3e)\n",
               k, x[k], approx, sin(x[k]), fabs(approx - sin(x[k])));
    }
    return 0;
}

