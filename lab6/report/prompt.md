# Lab6 进程调度 —— 模块三 Stride 调度算法（学号 2414113）

> 前置状态：前序 lab2–lab5 代码、模块一（`alloc_proc` / `interrupt_handler`）、
> 模块二 RR 均已完成；`default_sched_stride.c` 仍是 `//lab6 function3 YOUR CODE`，
> `sched_init()` 仍默认 `&default_sched_class`。

[PROMPT]
需要完成实验六的 Stride 调度算法：在 `kern/schedule/default_sched_stride.c` 中标有
`//lab6 function3 YOUR CODE` 的位置，用斜堆优先队列实现完整的 Stride 调度类，
并在 `kern/schedule/sched.c` 的 `sched_init()` 中把当前调度类切换为 Stride。

[RELY]
`struct sched_class`（name/init/enqueue/dequeue/pick_next/proc_tick 函数指针）、
`struct run_queue`（run_list/proc_num/max_time_slice/lab6_run_pool）、
`struct proc_struct`（rq/run_link/time_slice/need_resched/lab6_run_pool/lab6_stride/lab6_priority）、
`skew_heap_entry_t` 与 `skew_heap_init()/skew_heap_insert()/skew_heap_remove()`、
`compare_f`、`le2proc()`、`list_init()/list_empty()`、`assert()`、`MAX_TIME_SLICE`、
`default_sched.h` 中已声明的 `default_sched_class` 与 `stride_sched_class`、
`kern/schedule/sched.c` 中的 `sched_init()`。

[GUARANTEE]
必须在 `default_sched_stride.c` 中实现以下 6 个函数，并定义调度类实例：

```c
static int  proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);
struct sched_class stride_sched_class = { .name = "stride_scheduler", ... };
```

约束与保证：

1. `stride_sched_class.name` 必须是字符串 `"stride_scheduler"`，五个函数指针全部非空
   （`tools/test_lab6.c` 会断言 name 与指针，评测输出 `[Test Stride Scheduler] PASS`）。
2. 步长 `pass = BIG_STRIDE / priority`，`BIG_STRIDE` 取 `0x7FFFFFFF`；
   **priority 为 0 时必须按 1 处理，绝不能拿 0 做除数**（现有 `alloc_proc()` 把
   `lab6_priority` 初始化为 0，这是必须处理的真实隐患）。
3. 比较函数必须处理 32 位无符号溢出：返回 `(int)(a->lab6_stride - b->lab6_stride)`，
   不能直接比较两个 `uint32_t`。
4. `stride_init()`：初始化 `rq->run_list` 为空链表，`rq->lab6_run_pool = NULL`，
   `rq->proc_num = 0`，并设置 `rq->max_time_slice = MAX_TIME_SLICE`
   （单元测试对 `memset` 0 的局部 `run_queue` 直接调用本函数）。
5. `stride_enqueue()`：断言 `proc->lab6_run_pool` 尚未入堆；`time_slice <= 0` 或
   超过 `max_time_slice` 时重置为 `max_time_slice`；调用 `skew_heap_insert()` 入堆；
   设置 `proc->rq = rq`；`rq->proc_num++`。
6. `stride_dequeue()`：断言进程确实在本运行队列中；调用 `skew_heap_remove()` 摘除；
   `rq->proc_num--`；不得破坏 `lab6_run_pool` 节点的可复用性。
7. `stride_pick_next()`：`rq->lab6_run_pool == NULL` 时返回 `NULL`；
   否则取堆顶节点，用 `le2proc()` 反查进程，执行
   `proc->lab6_stride += BIG_STRIDE / (proc->lab6_priority ? proc->lab6_priority : 1)`
   后返回该进程（只更新、不摘除，摘除由框架调用 dequeue 完成）。
8. `stride_proc_tick()`：`time_slice > 0` 时减 1；等于 0 时设置 `proc->need_resched = 1`；
   不负责补充时间片（补充在下次 enqueue）。
9. `sched_init()` 中 `sched_class = &default_sched_class;` 改为 `&stride_sched_class;`，
   其余代码不动。
10. 不得修改函数签名；保留 `//lab6 function3` 注释，把 `YOUR CODE` 替换为学号 `2414113`；
    除上述两个文件外不改动其他源文件。
11. 测试过程中要注意终端状态，不能随便开大量终端，不要使用VSCode的任务，如果发现终端卡死，应终止该终端进程。执行长时间指令必须设置约束时间，或者用另一个终端监控其状态，不允许无限运行。

[SPECIFICATION]
Stride 调度行为规格：

- 每个可运行进程维护 `lab6_stride`（已消耗的调度权）与 `pass`（每次被调度后 stride 的增量）。
- 每次调度选择当前 stride 最小的进程运行；运行后 `stride += BIG_STRIDE / priority`，
  因此经过足够多轮次后，各进程获得的 CPU 时间片数与 priority 成正比。
- 单次连续运行上限为 `rq->max_time_slice` 个时钟节拍；时间片耗尽由 `proc_tick`
  置 `need_resched`，trap 返回用户态前统一调用 `schedule()` 完成切换。
- 运行队列用斜堆组织，堆顶即 stride 最小者；`lab6_run_pool` 是进程在堆中的节点，
  `rq->lab6_run_pool` 是堆根指针。
- 空队列、重复入队、重复出队、priority 为 0、stride 溢出都属必须显式处理的边界情况。
- 输出侧：`make grade` 应依次出现 `sched class: stride_scheduler`、
  `[Test RR Scheduler] PASS`、`[Test Stride Scheduler] PASS`、
  `set priority to 5/4/3/2/1`、`all user-mode processes have quit.`、
  `init check memory pass.`，总分 `60/60`。

[VERIFY]

1. `make` 编译无 error、无新增 warning；
2. `make grade`（或等价注入 `tools/test_lab6.c` 后运行 priority 程序）总分 60/60；
3. `priority` 程序中 5 个不同优先级子进程的完成顺序/耗时与优先级大致成比例；
4. 切回 RR（`sched_init` 临时改回 `default_sched_class`）仍能编译并通过 RR 测试，
   证明两个调度类互不干扰。

[ITERATION NOTES]
（迭代过程记录：AI 首次生成后若出现问题的现象、定位与修正，实验报告中需展开。）
