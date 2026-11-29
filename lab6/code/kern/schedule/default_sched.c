#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>

//lab6 function2 [2411617]
// Round Robin（时间片轮转）调度类实现。
// 运行队列使用 rq->run_list 双向链表：enqueue 追加到队尾，pick_next 取队首，
// 每个时钟节拍由 proc_tick 消耗 time_slice，耗尽后设置 need_resched。
// 本模块不感知优先级，也不使用斜堆（lab6_run_pool 属于 Stride 调度类）。

// RR_init - 初始化 RR 运行队列
// 前置：rq 有效，内存可能全 0；不依赖任何进程或全局状态。
// 后置：run_list 为空双向循环链表，proc_num == 0，
//       max_time_slice == MAX_TIME_SLICE。
// 说明：单元测试会对 memset 0 的局部 run_queue 直接调用本函数并断言
//       max_time_slice 的值，因此这里必须自行设置时间片上限。
static void
RR_init(struct run_queue *rq)
{
    list_init(&(rq->run_list));
    rq->proc_num = 0;
    rq->max_time_slice = MAX_TIME_SLICE;
}

// RR_enqueue - 把可运行进程追加到 RR 运行队列队尾
// 前置：proc->run_link 已初始化且当前不在任何队列中；调用方已持有运行队列锁。
// 后置：proc 位于队尾，proc->rq == rq，proc_num 加 1；
//       时间片非法（<= 0 或超过上限）时重置为 max_time_slice，
//       否则保留剩余时间片，避免被抢占/主动让出后丢失剩余配额。
static void
RR_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    // 重复入队会破坏 run_link 和 proc_num，必须由断言暴露
    assert(list_empty(&(proc->run_link)));
    // run_list 是哨兵，插入到它之前即追加到队尾，保证 FIFO 轮转顺序
    list_add_before(&(rq->run_list), &(proc->run_link));
    // 记录进程当前所属的运行队列
    proc->rq = rq;
    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice)
    {
        // 新进程或非法时间片：补满一个完整时间片
        proc->time_slice = rq->max_time_slice;
    }
    rq->proc_num++;
}

// RR_dequeue - 从 RR 运行队列摘除指定进程
// 前置：proc->run_link 已链接且 proc->rq == rq；否则说明框架状态不一致。
// 后置：run_link 摘链并恢复为自环，proc_num 减 1；
//       proc->rq 保持原值，下一次 enqueue 会重新绑定。
static void
RR_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    // 空队列、错误队列或重复出队都属于调度框架状态错误
    assert(!list_empty(&(proc->run_link)) && proc->rq == rq);
    // 用 list_del_init 而不是 list_del，保证 run_link 出队后仍可安全复用
    list_del_init(&(proc->run_link));
    rq->proc_num--;
}

// RR_pick_next - 选择队首进程作为下一个运行进程
// 前置：rq 有效。
// 后置：队列非空时返回队首进程，队列为空时返回 NULL；
//       本函数只窥视队首，不摘链、不修改任何调度字段，
//       实际出队由框架在选中后调用 RR_dequeue 完成。
static struct proc_struct *
RR_pick_next(struct run_queue *rq)
{
    if (list_empty(&(rq->run_list)))
    {
        return NULL;
    }
    // run_list 的 next 即队首；le2proc 把链表节点转换回进程控制块
    list_entry_t *le = list_next(&(rq->run_list));
    return le2proc(le, run_link);
}

// RR_proc_tick - 处理一次时钟节拍，消耗当前进程的时间片
// 前置：proc 为当前运行进程；框架在每个时钟中断调用一次。
//       参数 rq 仅用于统一调度类接口签名，RR 内部不需要使用。
// 后置：time_slice 大于 0 时减 1；耗尽或遇到非法负值时置 0，
//       并设置 need_resched，通知 trap 返回路径重新调度；
//       本函数不补满时间片，补满动作发生在下一次 RR_enqueue。
static void
RR_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->time_slice > 0)
    {
        proc->time_slice--;
    }
    else
    {
        // 防御非法负值：保持时间片为 0，避免负数继续传播
        proc->time_slice = 0;
    }
    if (proc->time_slice == 0)
    {
        // 时间片耗尽，trap 返回用户态时会触发 schedule()
        proc->need_resched = 1;
    }
}

// default_sched_class - 把 RR 的五个操作注册到通用调度框架
// sched_init() 会把 sched_class 指向本实例；name 需与评测断言完全一致。
struct sched_class default_sched_class = {
    .name = "RR_scheduler",
    .init = RR_init,
    .enqueue = RR_enqueue,
    .dequeue = RR_dequeue,
    .pick_next = RR_pick_next,
    .proc_tick = RR_proc_tick,
};
