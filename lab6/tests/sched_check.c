#include <assert.h>
#include <default_sched.h>
#include <proc.h>
#include <stdio.h>
#include <string.h>

// Run before proc_init with CHECK=1. No artificial task is published to the OS.
static struct proc_struct jobs[5];

static void reset_jobs(void)
{
    memset(jobs, 0, sizeof(jobs));
    for (int i = 0; i < 5; i++)
    {
        jobs[i].pid = i;
        jobs[i].state = PROC_RUNNABLE;
        jobs[i].lab6_priority = 1;
        list_init(&jobs[i].run_link);
        skew_heap_init(&jobs[i].lab6_run_pool);
    }
}

static struct proc_struct *take(struct sched_class *cls, struct run_queue *rq)
{
    struct proc_struct *p = cls->pick_next(rq);
    assert(p && p->rq == rq);
    cls->dequeue(rq, p);
    assert(p->rq == NULL && list_empty(&p->run_link));
    return p;
}

static void check_edges(void)
{
    struct run_queue rq;
    struct sched_class *rr = &default_sched_class, *st = &stride_sched_class;
    reset_jobs();
    rr->init(&rq);
    assert(!rr->pick_next(&rq));
    jobs[0].time_slice = -1;
    jobs[1].time_slice = 2;
    jobs[2].time_slice = MAX_TIME_SLICE + 1;
    for (int i = 0; i < 3; i++)
    {
        rr->enqueue(&rq, &jobs[i]);
    }
    assert(jobs[0].time_slice == MAX_TIME_SLICE && jobs[2].time_slice == MAX_TIME_SLICE);
    assert(take(rr, &rq) == jobs);
    assert(take(rr, &rq) == &jobs[1]);
    rr->proc_tick(&rq, &jobs[1]);
    assert(jobs[1].time_slice == 1 && !jobs[1].need_resched);
    rr->proc_tick(&rq, &jobs[1]);
    rr->proc_tick(&rq, &jobs[1]);
    assert(jobs[1].time_slice == 0 && jobs[1].need_resched);
    assert(take(rr, &rq) == &jobs[2] && !rq.proc_num && !rr->pick_next(&rq));

    st->init(&rq);
    assert(!st->pick_next(&rq));
    jobs[0].lab6_stride = 0xfffffff0U;
    jobs[1].lab6_stride = 0x10U;
    jobs[0].lab6_priority = 0;
    jobs[1].lab6_priority = 0xffffffffU;
    st->enqueue(&rq, &jobs[0]);
    st->enqueue(&rq, &jobs[1]);
    assert(take(st, &rq) == &jobs[0] && jobs[0].lab6_stride == 0x7fffffefU);
    st->enqueue(&rq, &jobs[0]);
    assert(take(st, &rq) == &jobs[1] && jobs[1].lab6_stride == 0x11U);
    jobs[2].waking = 1;
    jobs[2].lab6_stride = 0x8000000fU;
    st->enqueue(&rq, &jobs[2]);
    assert(jobs[2].lab6_stride == 0x10U && take(st, &rq) == &jobs[2]);
    assert(take(st, &rq) == &jobs[0] && !rq.proc_num && !rq.lab6_run_pool);
    cprintf("RR and Stride edge checks passed.\n");
}

static void check_shares(struct sched_class *cls)
{
    struct run_queue rq;
    int count[5] = {0};
    reset_jobs();
    cls->init(&rq);
    for (int i = 0; i < 5; i++)
    {
        jobs[i].lab6_priority = i + 1;
        cls->enqueue(&rq, &jobs[i]);
    }
    for (int i = 0; i < 15000; i++)
    {
        struct proc_struct *p = take(cls, &rq);
        count[p->pid]++;
        p->need_resched = 0;
        do
        {
            cls->proc_tick(&rq, p);
        } while (!p->need_resched);
        cls->enqueue(&rq, p);
    }
    cprintf("%s dispatches:", cls->name);
    for (int i = 0; i < 5; i++)
    {
        int expected = (cls == &default_sched_class) ? 3000 : 1000 * (i + 1);
        cprintf(" %d", count[i]);
        assert(count[i] >= expected - 1 && count[i] <= expected + 1);
        cls->dequeue(&rq, &jobs[i]);
    }
    assert(!rq.proc_num && !cls->pick_next(&rq));
    cprintf("\n");
}

// All arrivals are processed at the beginning of a tick. A job preempted at
// the previous boundary has already rejoined the queue. Costs exclude switching.
static void simulate(struct sched_class *cls, int id, const int *at, const int *cost)
{
    struct run_queue rq;
    int remaining[4], done = 0, switches = 0, response = 0, turnaround = 0, wait = 0;
    struct proc_struct *running = NULL, *prev = NULL;
    reset_jobs();
    cls->init(&rq);
    for (int t = 0; done < 4; t++)
    {
        assert(t < 100);
        for (int i = 0; i < 4; i++)
        {
            if (at[i] == t)
            {
                remaining[i] = cost[i];
                jobs[i].burst_estimate = cost[i]; // ideal SJF predictor
                jobs[i].waking = 1;
                cls->enqueue(&rq, &jobs[i]);
                jobs[i].waking = 0;
            }
        }
        if (!running)
        {
            running = take(cls, &rq);
            if (prev && prev != running)
            {
                switches++;
            }
            prev = running;
            running->need_resched = 0;
        }
        int i = running->pid;
        if (remaining[i] == cost[i])
        {
            response += t - at[i];
        }
        cls->proc_tick(&rq, running);
        if (--remaining[i] == 0)
        {
            done++;
            turnaround += t + 1 - at[i];
            wait += t + 1 - at[i] - cost[i];
            running = NULL;
        }
        else if (running->need_resched)
        {
            cls->enqueue(&rq, running);
            running = NULL;
        }
    }
    assert(!rq.proc_num && !cls->pick_next(&rq));
    cprintf("case %d %s response=%d wait=%d turnaround=%d switches=%d\n",
            id, cls->name, response, wait, turnaround, switches);
}

void sched_check(void)
{
    check_edges();
    check_shares(&default_sched_class);
    check_shares(&stride_sched_class);
    check_shares(&cfs_sched_class);
    struct sched_class *classes[] = {&fifo_sched_class, &sjf_sched_class,
                                    &default_sched_class, &stride_sched_class,
                                    &cfs_sched_class};
    const int batch[] = {0, 0, 0, 0}, mixed[] = {15, 2, 6, 1};
    const int staggered[] = {0, 1, 2, 3}, convoy[] = {12, 4, 1, 3};
    for (int i = 0; i < 5; i++)
    {
        simulate(classes[i], 1, batch, mixed);
        simulate(classes[i], 2, staggered, convoy);
    }
    cprintf("Scheduling comparisons passed.\n");
}
