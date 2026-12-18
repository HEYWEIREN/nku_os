#include <ulib.h>
#include <stdio.h>
#include <syscall.h>

#define JOBS 4
#define TICK_MS 10

struct job {
    uint32_t ticks;
    uint32_t priority;
};

// 按进程实际获得的 CPU 节拍计量工作量，排队不消耗作业预算。
static void run_until(unsigned target)
{
    while (sys_cpu_ticks() < target) {
        for (volatile int spin = 0; spin < 1000; spin++) {
        }
    }
}

static void run_case(const char *name, const struct job jobs[JOBS])
{
    int pid[JOBS];
    unsigned total_response = 0, total_wait = 0, total_turnaround = 0;
    cprintf("case %s (ms)\n", name);
    for (int i = 0; i < JOBS; i++) {
        unsigned submitted = gettime_msec();
        pid[i] = sys_fork_job(jobs[i].ticks, jobs[i].priority);
        assert(pid[i] >= 0);
        if (pid[i] == 0) {
            unsigned response = gettime_msec() - submitted;
            run_until(jobs[i].ticks);
            unsigned turnaround = gettime_msec() - submitted;
            // 短作业的两项测量值分别存入退出码的高、低 16 位。
            assert(response < 32768 && turnaround < 65536);
            exit((response << 16) | turnaround);
        }
    }

    int status[JOBS];
    for (int i = 0; i < JOBS; i++) {
        assert(waitpid(pid[i], &status[i]) == 0 && status[i] >= 0);
    }
    for (int i = 0; i < JOBS; i++) {
        unsigned response = status[i] >> 16;
        unsigned turnaround = status[i] & 0xffff;
        unsigned service = jobs[i].ticks * TICK_MS;
        assert(turnaround >= service);
        unsigned waiting = turnaround - service;
        cprintf("job %d service=%d priority=%d response=%d wait=%d turnaround=%d\n",
                i, service, jobs[i].priority, response, waiting, turnaround);
        total_response += response;
        total_wait += waiting;
        total_turnaround += turnaround;
    }
    cprintf("avg %s response=%d wait=%d turnaround=%d ms\n", name,
            total_response / JOBS, total_wait / JOBS, total_turnaround / JOBS);
}

// 长作业已经运行两个节拍时，再提交一个短作业，观察抢占时机。
static void late_arrival(void)
{
    int parent = sys_fork_job(14, 1);
    assert(parent >= 0);
    if (parent == 0) {
        run_until(2);
        unsigned submitted = gettime_msec();
        int child = sys_fork_job(2, 4);
        assert(child >= 0);
        if (child == 0) {
            unsigned response = gettime_msec() - submitted;
            run_until(2);
            exit(response);
        }
        run_until(14);
        int response;
        assert(waitpid(child, &response) == 0 && response >= 0);
        exit(response);
    }
    int response;
    assert(waitpid(parent, &response) == 0 && response >= 0);
    cprintf("late arrival: short job response=%d ms\n", response);
}

int main(void)
{
    static const struct job mixed[JOBS] = {{16, 1}, {2, 1}, {8, 1}, {4, 1}};
    static const struct job weighted[JOBS] = {{7, 1}, {7, 4}, {7, 2}, {7, 3}};
    static const struct job ties[JOBS] = {{6, 2}, {6, 2}, {6, 2}, {6, 2}};
    run_case("mixed", mixed);
    run_case("weighted", weighted);
    run_case("ties", ties);
    late_arrival();
    cprintf("schedbench passed\n");
    return 0;
}
