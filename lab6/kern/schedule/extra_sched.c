#include <proc.h>
#include <default_sched.h>

// The three extensions share RR's intrusive queue and membership checks.
static void queue_init(struct run_queue *rq)
{
    default_sched_class.init(rq);
    rq->min_vruntime = 0;
}

static void queue_push(struct run_queue *rq, struct proc_struct *p)
{
    default_sched_class.enqueue(rq, p);
}

static void queue_remove(struct run_queue *rq, struct proc_struct *p)
{
    default_sched_class.dequeue(rq, p);
}

static struct proc_struct *fifo_pick(struct run_queue *rq)
{
    return default_sched_class.pick_next(rq);
}

static void fifo_tick(struct run_queue *rq, struct proc_struct *p)
{
    // No timer preemption. Blocking, exit and explicit yield still reschedule.
}

struct sched_class fifo_sched_class = {
    .name = "FIFO_scheduler",
    .init = queue_init,
    .enqueue = queue_push,
    .dequeue = queue_remove,
    .pick_next = fifo_pick,
    .proc_tick = fifo_tick,
};

static void sjf_push(struct run_queue *rq, struct proc_struct *p)
{
    if (p->burst_estimate == 0)
    {
        p->burst_estimate = rq->max_time_slice;
    }
    if (p->burst_ticks != 0)
    {
        // Exponential averaging with equal weights, rounded up.
        p->burst_estimate = ((uint64_t)p->burst_estimate + p->burst_ticks + 1) / 2;
        p->burst_ticks = 0;
    }
    queue_push(rq, p);
}

static struct proc_struct *sjf_pick(struct run_queue *rq)
{
    struct proc_struct *best = NULL;
    list_entry_t *le = &rq->run_list;
    while ((le = list_next(le)) != &rq->run_list)
    {
        struct proc_struct *p = le2proc(le, run_link);
        if (best == NULL || p->burst_estimate < best->burst_estimate)
        {
            best = p;
        }
    }
    return best;
}

static void sjf_tick(struct run_queue *rq, struct proc_struct *p)
{
    p->burst_ticks++;
}

struct sched_class sjf_sched_class = {
    .name = "SJF_scheduler",
    .init = queue_init,
    .enqueue = sjf_push,
    .dequeue = queue_remove,
    .pick_next = sjf_pick,
    .proc_tick = sjf_tick,
};

// Teaching version of weighted virtual runtime. A linear scan suffices for
// these small queues. Equal keys retain arrival order.
static void cfs_push(struct run_queue *rq, struct proc_struct *p)
{
    if (p->vruntime < rq->min_vruntime)
    {
        p->vruntime = rq->min_vruntime;
    }
    queue_push(rq, p);
}

static struct proc_struct *cfs_pick(struct run_queue *rq)
{
    struct proc_struct *best = NULL;
    list_entry_t *le = &rq->run_list;
    while ((le = list_next(le)) != &rq->run_list)
    {
        struct proc_struct *p = le2proc(le, run_link);
        if (best == NULL || p->vruntime < best->vruntime)
        {
            best = p;
        }
    }
    if (best != NULL)
    {
        rq->min_vruntime = best->vruntime;
    }
    return best;
}

static void cfs_tick(struct run_queue *rq, struct proc_struct *p)
{
    uint32_t weight = p->lab6_priority ? p->lab6_priority : 1;
    p->vruntime += (1ULL << 32) / weight;
    // Reconsider the minimum once per tick if another task is ready.
    if (rq->proc_num != 0)
    {
        p->need_resched = 1;
    }
    else
    {
        rq->min_vruntime = p->vruntime;
    }
}

struct sched_class cfs_sched_class = {
    .name = "CFS_demo",
    .init = queue_init,
    .enqueue = cfs_push,
    .dequeue = queue_remove,
    .pick_next = cfs_pick,
    .proc_tick = cfs_tick,
};
