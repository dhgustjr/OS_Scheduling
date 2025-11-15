#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define NPROC 10

typedef enum {
    STATE_READY,
    STATE_RUNNING,
    STATE_SLEEP,
    STATE_DONE
} state_t;

typedef struct {
    int pid;            // 시뮬레이션용 PID (0 ~ 9)
    int cpu_burst;      // 남은 CPU 버스트
    int remaining_tq;   // 남은 타임퀀텀
    state_t state;      // 현재 상태
    int io_time;        // I/O 대기 남은 시간
    int wait_time;      // ready 큐 대기 누적 시간
} PCB;

// 간단한 원형 큐 구현 (ready 큐용)
typedef struct {
    int data[NPROC];
    int head;
    int tail;
    int count;
} Queue;

void init_queue(Queue *q) {
    q->head = q->tail = q->count = 0;
}

int is_empty(Queue *q) {
    return q->count == 0;
}

int is_full(Queue *q) {
    return q->count == NPROC;
}

void enqueue(Queue *q, int x) {
    if (is_full(q)) return;
    q->data[q->tail] = x;
    q->tail = (q->tail + 1) % NPROC;
    q->count++;
}

int dequeue(Queue *q) {
    if (is_empty(q)) return -1;
    int x = q->data[q->head];
    q->head = (q->head + 1) % NPROC;
    q->count--;
    return x;
}

int all_done(PCB pcb[]) {
    for (int i = 0; i < NPROC; i++) {
        if (pcb[i].state != STATE_DONE)
            return 0;
    }
    return 1;
}

// 모든 프로세스의 remaining_tq가 0인지 확인
int all_tq_zero(PCB pcb[]) {
    for (int i = 0; i < NPROC; i++) {
        if (pcb[i].state != STATE_DONE && pcb[i].remaining_tq > 0)
            return 0;
    }
    return 1;
}

double run_simulation(int time_quantum) {
    PCB pcb[NPROC];
    Queue ready;
    init_queue(&ready);

    // 초기화
    for (int i = 0; i < NPROC; i++) {
        pcb[i].pid = i;
        pcb[i].cpu_burst = (rand() % 10) + 1; // 1~10
        pcb[i].remaining_tq = time_quantum;
        pcb[i].state = STATE_READY;
        pcb[i].io_time = 0;
        pcb[i].wait_time = 0;
        enqueue(&ready, i);
    }

    int cur = -1;       // 현재 실행 중인 프로세스 인덱스 (-1이면 없음)
    int tick = 0;

    printf("\n=== 타임퀀텀 = %d 시뮬레이션 시작 ===\n", time_quantum);

    while (!all_done(pcb)) {
        tick++;

        // 1. SLEEP 프로세스 I/O 대기시간 감소
        for (int i = 0; i < NPROC; i++) {
            if (pcb[i].state == STATE_SLEEP) {
                pcb[i].io_time--;
                if (pcb[i].io_time <= 0 && pcb[i].state != STATE_DONE) {
                    pcb[i].state = STATE_READY;
                    enqueue(&ready, i);
                    // I/O 완료 → ready 큐로 복귀
                }
            }
        }

        // 2. READY 상태인 프로세스들의 대기시간 증가
        for (int i = 0; i < NPROC; i++) {
            if (pcb[i].state == STATE_READY) {
                pcb[i].wait_time++;
            }
        }

        // 3. 실행 중인 프로세스가 없으면 ready 큐에서 하나 꺼내기
        if (cur == -1) {
            cur = dequeue(&ready);
            if (cur != -1) {
                pcb[cur].state = STATE_RUNNING;
                // 남은 타임퀀텀이 0이라면 새로 채워주기
                if (pcb[cur].remaining_tq <= 0)
                    pcb[cur].remaining_tq = time_quantum;
            }
        }

        // 4. RUNNING 프로세스 실행
        if (cur != -1 && pcb[cur].state == STATE_RUNNING) {
            pcb[cur].remaining_tq--;
            pcb[cur].cpu_burst--;

            // CPU 버스트가 0이 된 경우: 종료 또는 I/O 수행
            if (pcb[cur].cpu_burst <= 0) {
                int do_io = rand() % 2; // 0이면 종료, 1이면 I/O 수행

                if (do_io == 0) {
                    // 종료
                    pcb[cur].state = STATE_DONE;
                    printf("[tick %3d] 프로세스 %d 종료\n", tick, pcb[cur].pid);
                } else {
                    // I/O 수행
                    pcb[cur].state = STATE_SLEEP;
                    pcb[cur].io_time = (rand() % 5) + 1; // 1~5
                    printf("[tick %3d] 프로세스 %d I/O 요청 (대기시간 %d)\n",
                           tick, pcb[cur].pid, pcb[cur].io_time);
                    // I/O 후에도 다시 CPU를 쓰게 하고 싶다면
                    // cpu_burst를 새로 랜덤으로 주는 방식도 가능
                    // 여기서는 한 번만 CPU 버스트를 사용한다고 가정
                }
                cur = -1; // CPU 반환
            }
            // 아직 CPU 버스트 남아있고, 타임퀀텀이 0이 된 경우 → RR 스위칭
            else if (pcb[cur].remaining_tq <= 0) {
                pcb[cur].state = STATE_READY;
                enqueue(&ready, cur);
                cur = -1;
            }
        }

        // 5. 모든 프로세스의 타임퀀텀이 0이면 전체 초기화
        if (all_tq_zero(pcb)) {
            for (int i = 0; i < NPROC; i++) {
                if (pcb[i].state != STATE_DONE) {
                    pcb[i].remaining_tq = time_quantum;
                }
            }
        }

        // 너무 길어지는 걸 막기 위해 필요하면 tick 제한을 둘 수도 있음
        // if (tick > 10000) break;
    }

    // 평균 대기시간 계산
    int total_wait = 0;
    for (int i = 0; i < NPROC; i++) {
        total_wait += pcb[i].wait_time;
    }
    double avg_wait = (double)total_wait / NPROC;

    printf("=== 타임퀀텀 = %d 종료: 평균 대기시간 = %.2f (tick 단위) ===\n",
           time_quantum, avg_wait);

    return avg_wait;
}

int main(void) {
    srand((unsigned int)time(NULL));

    int quanta[] = {1, 2, 4, 8};
    int nq = sizeof(quanta) / sizeof(quanta[0]);

    for (int i = 0; i < nq; i++) {
        run_simulation(quanta[i]);
    }

    return 0;
}

