#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>
#include <clock.h>

//lab6 function2 2410867

static void RR_init(struct run_queue *rq)
{
    run_queue_init(rq);
}

static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc == idleproc || proc->rq == rq) {
        return;
    }
    assert(proc->rq == NULL && list_empty(&proc->run_link));
    refill_slice(rq, proc);
    proc->ready_since = ticks;
    list_add_before(&rq->run_list, &proc->run_link);
    proc->rq = rq;
    rq->proc_num++;
}

static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq && rq->proc_num > 0 && !list_empty(&proc->run_link));
    list_del_init(&proc->run_link);
    proc->rq = NULL;
    rq->proc_num--;
}

static struct proc_struct *RR_pick_next(struct run_queue *rq)
{
    if (list_empty(&rq->run_list)) {
        return NULL;
    }
    return le2proc(list_next(&rq->run_list), run_link);
}

static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    consume_slice(proc);
}

struct sched_class default_sched_class = {
    .name = "RR_scheduler",
    .init = RR_init,
    .enqueue = RR_enqueue,
    .dequeue = RR_dequeue,
    .pick_next = RR_pick_next,
    .proc_tick = RR_proc_tick,
};

// Challenge 1: 链表按就绪顺序排列，同等条件下先入队的进程优先。
static void nonpreemptive_tick(struct run_queue *rq, struct proc_struct *proc)
{
    // 运行到主动让出、阻塞或退出。
}

static uint32_t remaining_ticks(struct proc_struct *proc)
{
    if (proc->cpu_ticks >= proc->estimated_ticks) {
        return 0;
    }
    return proc->estimated_ticks - proc->cpu_ticks;
}

// SJF 在调度点选择最短作业，SRTF 还会在每个时钟节拍检查是否抢占。
static struct proc_struct *shortest_next(struct run_queue *rq)
{
    struct proc_struct *best = NULL;
    list_entry_t *head = &rq->run_list;
    for (list_entry_t *le = list_next(head); le != head; le = list_next(le)) {
        struct proc_struct *p = le2proc(le, run_link);
        if (best == NULL || remaining_ticks(p) < remaining_ticks(best)) {
            best = p;
        }
    }
    return best;
}

static void srtf_tick(struct run_queue *rq, struct proc_struct *proc)
{
    struct proc_struct *next = shortest_next(rq);
    if (next != NULL && remaining_ticks(next) < remaining_ticks(proc)) {
        proc->need_resched = 1;
    }
}

static struct proc_struct *priority_next(struct run_queue *rq)
{
    struct proc_struct *best = NULL;
    list_entry_t *head = &rq->run_list;
    for (list_entry_t *le = list_next(head); le != head; le = list_next(le)) {
        struct proc_struct *p = le2proc(le, run_link);
        if (best == NULL || p->lab6_priority > best->lab6_priority) {
            best = p;
        }
    }
    return best;
}

static struct proc_struct *hrrn_next(struct run_queue *rq)
{
    struct proc_struct *best = NULL;
    size_t now = ticks;
    list_entry_t *head = &rq->run_list;
    for (list_entry_t *le = list_next(head); le != head; le = list_next(le)) {
        struct proc_struct *p = le2proc(le, run_link);
        // 响应比 = 1 + 等待时间 / 预计服务时间，交叉相乘避免整数除法截断。
        if (best == NULL || (now - p->ready_since) * best->estimated_ticks >
                            (now - best->ready_since) * p->estimated_ticks) {
            best = p;
        }
    }
    return best;
}

struct sched_class fifo_sched_class = {
    .name = "FIFO_scheduler",
    .init = RR_init,
    .enqueue = RR_enqueue,
    .dequeue = RR_dequeue,
    .pick_next = RR_pick_next,
    .proc_tick = nonpreemptive_tick,
};

struct sched_class sjf_sched_class = {
    .name = "SJF_scheduler",
    .init = RR_init,
    .enqueue = RR_enqueue,
    .dequeue = RR_dequeue,
    .pick_next = shortest_next,
    .proc_tick = nonpreemptive_tick,
};

struct sched_class srtf_sched_class = {
    .name = "SRTF_scheduler",
    .init = RR_init,
    .enqueue = RR_enqueue,
    .dequeue = RR_dequeue,
    .pick_next = shortest_next,
    .proc_tick = srtf_tick,
};

struct sched_class hrrn_sched_class = {
    .name = "HRRN_scheduler",
    .init = RR_init,
    .enqueue = RR_enqueue,
    .dequeue = RR_dequeue,
    .pick_next = hrrn_next,
    .proc_tick = nonpreemptive_tick,
};

struct sched_class priority_sched_class = {
    .name = "priority_scheduler",
    .init = RR_init,
    .enqueue = RR_enqueue,
    .dequeue = RR_dequeue,
    .pick_next = priority_next,
    .proc_tick = RR_proc_tick,
};
