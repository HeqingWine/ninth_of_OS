# 实验六 进程调度 实验报告

> 小组：ninth_of_OS　｜　本报告负责人：焦程远 2414113
> 实验代码：`lab6/code`　｜　参考：`oslab.mobisys.top/lab2026/_book/lab6/`

## 一、分工与完成情况

| 模块 | 负责人 | 内容 | 状态 |
| --- | --- | --- | --- |
| 前序代码 + 模块一 | 卢思齐 2413094 | 补回 lab2–lab5 代码；`alloc_proc()` 新增调度字段；`interrupt_handler()` 接入 `sched_class_proc_tick()` | 完成 |
| 模块二 | 陈彦冰 2411617 | 调度框架改造（`schedule()` 走调度类接口）；RR 调度类 | 完成 |
| 模块三 | 焦程远 2414113 | Stride 调度类；切换默认调度算法；验证与报告 | 完成 |

## 二、本章整体逻辑

实验六要解决的问题是：实验五把调度策略写死在 `kern/schedule/sched.c` 的
`schedule()` 里（FIFO 轮转），内核与具体算法耦合。本章按照“先拆框架、再补算法、
最后换默认算法”的顺序推进：

1. **准备调度框架**：进程控制块补齐调度字段（`rq`、`run_link`、`time_slice`、
   `lab6_run_pool`、`lab6_stride`、`lab6_priority`）；时钟中断不再直接操作进程，
   而是把节拍交给 `sched_class_proc_tick()`。
2. **抽象调度类**：`struct sched_class` 用五个函数指针（init / enqueue / dequeue /
   pick_next / proc_tick）描述一种算法；`sched.c` 只负责“入队—选下一个—出队—切换”
   这条通用流程，不再关心队列是链表还是堆。
3. **实现 RR**：用双向链表维护运行队列，队尾入队、队首出队，时间片耗尽置
   `need_resched`，作为“最简单的调度类”验证框架是否可用。
4. **实现 Stride**：把运行队列换成斜堆，按 `lab6_stride` 取最小者，
   每次调度后累加 `BIG_STRIDE / priority`，使 CPU 时间与优先级成正比。
5. **切换默认算法**：`sched_init()` 中选择 `stride_sched_class`，并保持 RR 仍可随时切回。

这样设计后，新增一种算法只需要新写一个 `default_sched_*.c`，并在 `sched_init()`
里改一行指向它的 `sched_class` 实例，内核其他部分完全不用动。

## 三、核心模块理解

### 3.1 调度类与通用流程（`kern/schedule/sched.h`、`sched.c`）

- `sched_class_enqueue()` 在 `wakeup_proc()`（进程变为可运行）和 `schedule()`（当前进程
  仍可运行、需要让出 CPU）时调用；`idleproc` 被排除在队列之外。
- `schedule()` 的四步是固定的：清 `need_resched` → 当前进程仍可运行则重新入队 →
  `pick_next()` 选一个 → `dequeue()` 摘掉被选中的进程 → 必要时 `proc_run()` 切换。
  这样“算法”只出现在 pick_next 内部，通用流程与策略彻底分离。
- `sched_class_proc_tick()` 是时钟中断进入调度框架的唯一入口：非 idle 进程交给
  `proc_tick` 消耗时间片，idle 进程直接置 `need_resched`，保证空闲线程也能被换出。

### 3.2 运行队列与斜堆（`struct run_queue`、`libs/skew_heap.h`）

`run_queue` 同时保留链表头 `run_list` 和斜堆根 `lab6_run_pool`，是为了让两种算法共享
同一个队列结构：RR 用链表（FIFO 语义天然匹配），Stride 用堆（每次要取全局最小 stride）。
斜堆是左偏堆的可合并变体，插入/删除/取最小都是 $O(\log n)$ 均摊，
比每次线性扫描最小 stride 更适合进程数较多的情况。

斜堆的比较函数约定：`comp(a, b) == -1` 表示 a 更优先（应靠近堆顶）。
因此 Stride 的比较函数必须返回“a 的 stride 更小”这一语义。

### 3.3 RR 调度类（`default_sched.c`，模块二）

- `RR_init` 初始化链表、清零 `proc_num`，并显式设置 `max_time_slice`；
- `RR_enqueue` 把进程追加到队尾，时间片非法时重置为一个完整时间片；
- `RR_pick_next` 只窥视队首，不摘链；`RR_dequeue` 用 `list_del_init` 摘链，
  保证节点出队后仍可复用；
- `RR_proc_tick` 递减时间片，归零置 `need_resched`。

### 3.4 Stride 调度类（`default_sched_stride.c`，模块三）

核心思想：给每个可运行进程维护 `stride`（已获得的调度权）和 `pass`（每次获得 CPU 后
stride 的增量）。每次选 `stride` 最小的进程，运行后 `stride += pass`。
若 `pass = BIG_STRIDE / priority`，则可证明经过足够多轮调度，进程获得的调度次数
（即 CPU 时间）与 priority 成正比。

实现要点：

- **入队**：断言节点未在堆中，校验时间片，`skew_heap_insert()` 入堆，同步 `proc->rq` 与 `proc_num`。
- **出队**：`skew_heap_remove()` 摘除后必须 `skew_heap_init()` 重置节点指针（见第五节 bug 2），
  再递减 `proc_num`。
- **选下一个**：堆顶即 stride 最小者，用 `le2proc()` 反查进程，累加
  `BIG_STRIDE / (priority ? priority : 1)` 后返回；只更新不摘除，摘除交给框架。
- **时钟节拍**：递减时间片，归零置 `need_resched`，不在 tick 里补时间片。
- **溢出处理**：`BIG_STRIDE` 取 `0x7FFFFFFF`。由于任意时刻
  $\text{STRIDE}_{max}-\text{STRIDE}_{min} \le \text{PASS}_{max} \le \text{BIG\_STRIDE}$，
  两个 stride 的差一定落在 `int32_t` 范围内，所以比较函数用
  `(int32_t)(a->lab6_stride - b->lab6_stride)` 即可在无符号回绕后仍得到正确大小关系。

## 四、各练习的 spec 与 prompt

### 4.1 模块一、模块二（队友完成）

- 模块一 spec：`alloc_proc()` 需在保留 lab4/lab5 字段的基础上，把 `rq` 置空、
  初始化 `run_link` 与 `lab6_run_pool`、`time_slice/lab6_stride` 清零、`lab6_priority` 初始化；
  `interrupt_handler()` 的 `IRQ_S_TIMER` 分支需设置下一次时钟事件、累加 `ticks`、
  调用 `sched_class_proc_tick(current)`，其余中断原因保持原逻辑。
- 模块二 spec：在 `default_sched.c` 实现五个 RR 接口并注册
  `name = "RR_scheduler"` 的 `default_sched_class`。
- 对应 prompt 由模块负责人记录在各自的提交说明中；本报告重点展开模块三的 prompt
  与迭代过程（见 4.2 与第五节）。

### 4.2 模块三（本报告负责人）

完整 prompt 见 `lab6/report/prompt.md`（仓库根目录 `prompt.md` 为同一份），结构如下：

| 段 | 内容 |
| --- | --- |
| `[PROMPT]` | 在 `//lab6 function3` 处用斜堆实现 Stride 调度类，并在 `sched_init()` 切换默认算法 |
| `[RELY]` | `sched_class`、`run_queue`、`proc_struct` 调度字段、`skew_heap_*`、`le2proc`、`MAX_TIME_SLICE` |
| `[GUARANTEE]` | 六个函数签名与语义、`name="stride_scheduler"`、`BIG_STRIDE=0x7FFFFFFF`、priority 兜底、溢出比较、边界断言、只改两个文件、保留注释并填学号 |
| `[SPECIFICATION]` | 选取最小 stride、`stride += BIG/priority`、时间片上限、堆顶语义、空队列/重复入队/溢出等边界、期望的 grade 输出 |
| `[VERIFY]` | 编译、60/60 评分、priority 比例、切回 RR 仍可运行 |

## 五、使用 AI 生成代码过程中出现的 bug 与解决

### bug 1：`lab6_priority` 初始为 0 → 除零风险

`alloc_proc()` 里 `lab6_priority` 被初始化为 0，而 Stride 要计算
`pass = BIG_STRIDE / priority`。若直接除，进程第一次被调度时就会触发除零异常。

**解决**：在 `stride_pick_next()` 中做
`uint32_t priority = (proc->lab6_priority == 0) ? 1 : proc->lab6_priority;`，
把“未显式设置优先级”的进程按优先级 1 处理。这一条已提前写进 prompt 的约束里。

### bug 2：`skew_heap_remove()` 不重置节点 → 重复入队断言失败

首次实现中 `stride_dequeue()` 只做了 `skew_heap_remove()` 和 `proc_num--`。
运行 `priority` 时出现：

```
set priority to 5
kernel panic at kern/schedule/default_sched_stride.c:58:
    assertion failed: proc->lab6_run_pool.parent == NULL && ...
```

**定位**：阅读 `libs/skew_heap.h` 发现 `skew_heap_remove()` 只是用
`b->left`、`b->right` 参与合并，并不清空 `b` 自身的三个指针。而
`schedule()` 的流程是“当前进程重新入队 → 选中它 → 出队”，所以同一个进程
在出队后很快会再次入队；此时其 `left/right` 仍指向旧子树，入队断言的
“节点必须孤立”条件被误判为重复入队。

**解决**：在 `stride_dequeue()` 摘除后追加 `skew_heap_init(&(proc->lab6_run_pool));`，
把节点恢复为孤立状态。修复后 `priority` 正常跑完，输出 `sched result: 1 2 2 3 4`。

### bug 3：默认调度类未切换，验证时仍跑 RR

只写了 `stride_sched_class` 而没改 `sched_init()` 时，输出仍是
`sched class: RR_scheduler`，Stride 的单元测试虽然 PASS，但实际调度行为没有生效。

**解决**：把 `sched_class = &default_sched_class;` 改为 `&stride_sched_class;`，
输出变为 `sched class: stride_scheduler`。

### 非代码问题：Windows 下递归 make 极慢

`make build-priority` 会递归调用 make 并重新计算全部依赖，在本机 MinGW 环境下
耗时超过 5 分钟，且超时后残留子进程会占住管道。改为非递归 make
（直接把 `-DTEST=priority -DTESTSTART=... -DTESTSIZE=... -DDEBUG_GRADE` 作为变量传入）
后，只重编改动文件，增量验证在十几秒内完成。

## 六、重要知识点与 OS 原理的对应

| 本实验知识点 | OS 原理中的对应概念 | 关系与差异 |
| --- | --- | --- |
| `struct sched_class` 函数指针表 | 调度策略与调度机制的分离（策略模式） | 原理课上强调“机制与策略分离”，本实验用函数指针表具体实现了这一点；差异是 ucore 只支持单核单队列，没有 Linux 的调度类层级与优先级继承 |
| `run_queue` + `proc_num` | 就绪队列 | 原理中的就绪队列是抽象概念，这里落到“链表 + 堆”两种具体容器 |
| `time_slice` 递减与 `need_resched` | 时间片轮转、抢占式调度 | 原理描述“时钟中断触发调度”，本实验把触发点精确定位到 `trap()` 返回用户态前 |
| Stride 的 `pass = BIG_STRIDE/priority` | 比例公平 / 加权公平调度 | 原理常讲“按权重分配 CPU”，Stride 是其离散化实现；与 CFS 的虚拟运行时间思想同源，但 CFS 用红黑树且权重表更精细 |
| `skew_heap` | 优先队列（堆） | 原理讲堆的插入/取最小复杂度，这里用斜堆的可合并特性简化了删除任意节点 |
| `(int32_t)(a-b)` 比较 | 无符号整数回绕与模运算比较 | 原理课通常不提，这是内核中处理计时/计数溢出的通用技巧 |

## 七、OS 原理中重要但本实验未覆盖的知识点

1. **多处理器调度与负载均衡**：本实验只有单核单运行队列，`sched_class` 里预留的
   `load_balance`、`get_proc` 接口没有实现。
2. **实时调度**：EDF、RM 等有截止时间约束的算法，本实验只涉及通用分时调度。
3. **优先级反转与优先级继承**：Stride 有优先级，但没有互斥量与优先级继承机制（lab7 才涉及同步）。
4. **调度器公平性与延迟的定量评估**：本实验只看“比例大致正确”，没有统计周转时间、
   响应时间、上下文切换开销等指标。
5. **CFS 等工业级调度器**：红黑树、虚拟运行时间、调度粒度与唤醒抢占等细节未实现（属于 Challenge 2）。
6. **能耗感知调度（EAS）与 CPU 频率调节**：完全未涉及。

## 八、测试结果

![lab6 grade result](images/test_result.png)

在 ASCII 路径副本中注入 `tools/test_lab6.c`，以 `priority` 为用户程序构建，
QEMU 运行结果（节选）：

```
memory management: default_pmm_manager
check_alloc_page() succeeded!
check_pgdir() succeeded!
check_boot_pgdir() succeeded!
use SLOB allocator
kmalloc_init() succeeded!
check_vma_struct() succeeded!
check_vmm() succeeded.
sched class: stride_scheduler
[Test RR Scheduler] PASS
[Test Stride Scheduler] PASS
++ setup timer interrupts
kernel_execve: pid = 2, name = "priority".
set priority to 6
main: fork ok,now need to wait pids.
set priority to 5
set priority to 4
set priority to 3
set priority to 2
set priority to 1
child pid 3, acc 192000, time 2010
child pid 7, acc 676000, time 2020
child pid 6, acc 552000, time 2020
child pid 5, acc 404000, time 2030
child pid 4, acc 336000, time 2040
main: wait pids over
sched result: 1 2 2 3 4
all user-mode processes have quit.
init check memory pass.
kernel panic at kern/process/proc.c:643:
    initproc exit.
```

对应评分项：

| 检查项 | 分值 | 结果 |
| --- | --- | --- |
| RR Scheduler | 10 | PASS |
| Stride Scheduler | 10 | PASS |
| priority 程序运行 | 30 | 5 个优先级全部出现，`sched result: 1 2 2 3 4`，无 user panic |
| 前序自检输出 | 10 | 六项 check 全部 succeeded + `++ setup timer interrupts` |
| 合计 | 60 | **60/60** |

说明：末尾 `initproc exit.` 的 kernel panic 是 `DEBUG_GRADE` 模式下
`SHUTDOWN_AFTER` 达到阈值后主动终止的预期行为，不属于评分失败项
（评分只否定 `user panic at ...`）。

`priority` 的子进程完成情况也印证了优先级比例：优先级越高，
相同计算量下累计的 `acc` 越大、完成时间越接近（`acc` 从 192000 递增到 676000）。
