#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>

//lab6 function3 2413802

// 步长小于 2^31，两个 stride 的无符号差转为有符号数后可跨回绕比较。
#define BIG_STRIDE 0x7fffffffU

static int proc_stride_comp_f(void *a, void *b)
{
    struct proc_struct *left = le2proc(a, lab6_run_pool);
    struct proc_struct *right = le2proc(b, lab6_run_pool);
    int32_t diff = (int32_t)(left->lab6_stride - right->lab6_stride);
    if (diff == 0) {
        return 0;
    }
    return diff < 0 ? -1 : 1;
}

static void stride_init(struct run_queue *rq)
{
    run_queue_init(rq);
}

static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc == idleproc || proc->rq == rq) {
        return;
    }
    assert(proc->rq == NULL);
    refill_slice(rq, proc);
    rq->lab6_run_pool = skew_heap_insert(rq->lab6_run_pool, &proc->lab6_run_pool,
                                         proc_stride_comp_f);
    proc->rq = rq;
    rq->proc_num++;
}

static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq && rq->proc_num > 0 && rq->lab6_run_pool != NULL);
    rq->lab6_run_pool = skew_heap_remove(rq->lab6_run_pool, &proc->lab6_run_pool,
                                         proc_stride_comp_f);
    skew_heap_init(&proc->lab6_run_pool);
    proc->rq = NULL;
    rq->proc_num--;
}

static struct proc_struct *stride_pick_next(struct run_queue *rq)
{
    if (rq->lab6_run_pool == NULL) {
        return NULL;
    }
    struct proc_struct *proc = le2proc(rq->lab6_run_pool, lab6_run_pool);
    uint32_t priority = proc->lab6_priority;
    uint32_t pass = priority == 0 ? BIG_STRIDE : BIG_STRIDE / priority;
    // schedule 紧接着移除堆顶，下次入队时按更新后的 stride 排序。
    proc->lab6_stride += pass == 0 ? 1 : pass;
    return proc;
}

static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    consume_slice(proc);
}

struct sched_class stride_sched_class = {
    .name = "stride_scheduler",
    .init = stride_init,
    .enqueue = stride_enqueue,
    .dequeue = stride_dequeue,
    .pick_next = stride_pick_next,
    .proc_tick = stride_proc_tick,
};
