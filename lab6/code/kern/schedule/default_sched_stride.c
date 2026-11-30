#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>
#include <stdio.h>

//lab6 function3 [2414113]
// Stride 调度类：以斜堆（skew heap）作为优先队列，堆顶始终是 lab6_stride 最小的进程。
// 每次选中进程后给它累加 pass = BIG_STRIDE / priority，使长期 CPU 时间与优先级成正比。

// BIG_STRIDE 取 0x7FFFFFFF：
//   可证任意时刻 STRIDE_MAX - STRIDE_MIN <= PASS_MAX <= BIG_STRIDE，
//   因此两个 stride 之差一定落在 int32_t 可表示范围内，
//   用 (int32_t)(a - b) 比较即可在无符号溢出后仍得到正确的大小关系。
#define BIG_STRIDE 0x7FFFFFFF

// proc_stride_comp_f - 斜堆比较函数
// 返回 -1 表示 a 的 stride 更小（a 应靠上堆顶），1 表示 b 更小，0 表示相等。
// 注意必须用差值转有符号再比较，不能直接比较两个 uint32_t，否则溢出后排序会错乱。
static int
proc_stride_comp_f(void *a, void *b)
{
    struct proc_struct *p = le2proc(a, lab6_run_pool);
    struct proc_struct *q = le2proc(b, lab6_run_pool);
    int32_t c = p->lab6_stride - q->lab6_stride;
    if (c > 0)
    {
        return 1;
    }
    else if (c == 0)
    {
        return 0;
    }
    else
    {
        return -1;
    }
}

// stride_init - 初始化运行队列
// 单元测试会对 memset 0 的局部 run_queue 直接调用本函数，
// 因此 max_time_slice 必须在这里显式设置，不能依赖外部初始化。
static void
stride_init(struct run_queue *rq)
{
    list_init(&(rq->run_list));
    rq->lab6_run_pool = NULL;
    rq->proc_num = 0;
    rq->max_time_slice = MAX_TIME_SLICE;
}

// stride_enqueue - 把进程插入斜堆优先队列
static void
stride_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    // 重复入队会让堆出现同一节点两次，必须由断言暴露
    assert(proc->lab6_run_pool.parent == NULL &&
           proc->lab6_run_pool.left == NULL &&
           proc->lab6_run_pool.right == NULL);
    // 新进程或非法时间片补满一个完整时间片；被抢占/主动让出的进程保留剩余配额
    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice)
    {
        proc->time_slice = rq->max_time_slice;
    }
    // skew_heap_insert 内部会 skew_heap_init(b)，把节点重置为孤立状态后并入堆
    rq->lab6_run_pool = skew_heap_insert(rq->lab6_run_pool,
                                         &(proc->lab6_run_pool),
                                         proc_stride_comp_f);
    proc->rq = rq;
    rq->proc_num++;
}

// stride_dequeue - 从斜堆中摘除指定进程
static void
stride_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    // 进程必须确实属于本运行队列，否则说明调度框架状态已不一致
    assert(proc->rq == rq && rq->lab6_run_pool != NULL);
    rq->lab6_run_pool = skew_heap_remove(rq->lab6_run_pool,
                                         &(proc->lab6_run_pool),
                                         proc_stride_comp_f);
    // skew_heap_remove 只用 b->left/right 参与合并，并不会重置 b 自身，
    // 若不清理，同一进程下次 enqueue 时断言会误报"重复入队"（priority 场景必现）。
    skew_heap_init(&(proc->lab6_run_pool));
    rq->proc_num--;
}

// stride_pick_next - 选出 stride 最小的进程，并为其累加 pass
// 只做"选中 + 更新 stride"，不摘链；摘链由框架随后调用 stride_dequeue 完成。
static struct proc_struct *
stride_pick_next(struct run_queue *rq)
{
    if (rq->lab6_run_pool == NULL)
    {
        return NULL;
    }
    struct proc_struct *proc = le2proc(rq->lab6_run_pool, lab6_run_pool);
    // alloc_proc 把 lab6_priority 初始化为 0，这里必须兜底为 1，避免除零
    uint32_t priority = (proc->lab6_priority == 0) ? 1 : proc->lab6_priority;
    proc->lab6_stride += BIG_STRIDE / priority;
    return proc;
}

// stride_proc_tick - 每个时钟节拍消耗当前进程一个时间片
static void
stride_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    (void)rq;
    if (proc->time_slice > 0)
    {
        proc->time_slice--;
    }
    else
    {
        // 防御非法负值：保持为 0，避免负数继续传播
        proc->time_slice = 0;
    }
    if (proc->time_slice == 0)
    {
        // 时间片耗尽，trap 返回用户态前会触发 schedule()
        proc->need_resched = 1;
    }
}

// stride_sched_class - 把 Stride 的五个操作注册到通用调度框架
// name 必须与 tools/test_lab6.c 的断言完全一致。
struct sched_class stride_sched_class = {
    .name = "stride_scheduler",
    .init = stride_init,
    .enqueue = stride_enqueue,
    .dequeue = stride_dequeue,
    .pick_next = stride_pick_next,
    .proc_tick = stride_proc_tick,
};

