# 操作系统实验报告

## 实验基本信息

| 项目 | 内容 |
| --- | --- |
| **实验名称** | Lab 6: 进程调度 |
| **小组成员** | 2413094-卢思齐、2414113-焦程远、2411617-陈彦冰 |
| **完成日期** | 2026-11-30 |

### 小组分工

| 成员 | 负责的练习/模块 |
| --- | --- |
| 2413094-卢思齐 | 模块一<调度器框架准备、代码更新与理解> |
| 2411617-陈彦冰 | 模块二<Round Robin 调度算法> |
| 2414113-焦程远 | 模块三<Stride Scheduling 调度算法> |

***

## 一、实验目的

本实验的主要目的是：

- 理解操作系统的调度管理机制
- 熟悉 ucore 的系统调度器框架，实现缺省的Round-Robin 调度算法
- 基于调度器框架实现一个(Stride Scheduling)调度算法来替换缺省的调度算法

***

## 二、实验环境

| 成员 | AI 编程工具 | 底层模型 | 备注 |
| --- | --- | --- | --- |
| 2413094-卢思齐 | Copilot（VS Code插件） | DeepSeek-V4-pro | 自定义Agent |
| 2411617-陈彦冰 | Claude Code（VS Code插件） | DeepSeek-Flash |  |
| 2414113-焦程远 | Copilot（VS Code插件） | DeepSeek-V4-pro | 自定义Agent |

**说明：**

- **AI 编程工具**：指具体使用的终端工具、编辑器插件、桌面应用或浏览器界面
- **底层模型**：指该工具使用的大语言模型及版本

***

## 三、实验整体逻辑分析

### 3.1 本节的逻辑主线

本章围绕**进程调度**这一核心主题展开。到此为止，内核已经能够创建进程、保存和恢复上下文，但还缺少一条明确的规则来决定"多个就绪进程同时存在时，CPU 接下来交给谁"。本章要解决的问题正是这个分配问题：由谁、按什么规则选出下一个运行的进程，每个进程一次能连续运行多久，以及不同优先级的进程应当分到多少 CPU 时间。

本章的重点是**机制与策略的分离**：内核只保留一条通用的调度流程，而"选哪个进程、何时切换"交给可替换的调度类（`struct sched_class`）和运行队列（`struct run_queue`）实现。

### 3.2 功能的逐步实现

1. 首先实现**进程控制块与时钟中断的 Lab 6 更新**
    - 调度框架要运转，前提是每个进程在进入运行队列之前就带有确定的调度状态，并且时钟中断能把节拍送进调度类：`alloc_proc()` 补齐 `rq`、`run_link`、`time_slice`、`lab6_run_pool`、`lab6_stride`、`lab6_priority`，`interrupt_handler()` 在 `IRQ_S_TIMER` 分支调用 `sched_class_proc_tick(current)`。这一步不涉及任何具体算法，却决定了后面的调度类能否被真正驱动。
2. 接着理解**调度器框架的调用关系**
    - 框架用 `sched_class` 的五个函数指针把策略抽象出来：`init` 由 `sched_init()` 调用，`enqueue` 由 `wakeup_proc()` 调用，`pick_next` 与 `dequeue` 由 `schedule()` 调用，`proc_tick` 由时钟中断调用。只有先弄清楚这些调用时机以及 `need_resched` 的作用，随后写出的调度类才会被框架正确接入，而不是成为一段永远不会执行的代码。
3. 然后实现**Round Robin 调度类**
    - 它是最简单的时间片轮转：运行队列是一条链表，取队首作为下一个进程，每次时钟节拍把时间片减一，减到零就置 `need_resched`。用它第一次把"入队—选择—出队—重新入队"的流程跑通，可以在算法最简单的条件下验证框架接入（`default_sched_class`）是否正确，为后面更复杂的策略排除框架层面的错误。
4. 最后实现 **Stride 调度类并切换当前调度类**
    - Stride 复用同一套调度类接口，但把运行队列换成斜堆，把"取队首"换成"取 stride 最小者并按优先级累加 pass"，还要处理无符号整数溢出和优先级为 0 的情况。此时框架已经由 RR 验证过，问题范围可以收敛到"数据结构与选择规则"本身；实现完成后在 `sched_init()` 中把当前调度类切换为 `stride_sched_class`，完成从"时间片均分"到"按优先级分配"的过渡。

***

## 四、实验内容与实现

### 功能模块一：调度器框架准备、代码更新与理解

**负责人：** 2413094-卢思齐

#### 模块功能描述

**需要实现/修改的函数：**

```c
// kern/trap/proc.c：修改现有函数
static struct proc_struct *alloc_proc(void);

// kern/trap/trap.c：修改现有函数
void interrupt_handler(struct trapframe *tf);
```

**功能说明：**

- 该模块在整个系统中的作用
    - 模块一对应 `kern/process/proc.c` 的 `alloc_proc()` 与 `kern/trap/trap.c` 的 `interrupt_handler()` 两处 Lab 6 更新，是调度框架与既有进程管理、中断处理之间的"接入层"。`alloc_proc()` 是所有进程诞生的唯一入口，负责分配 PCB，并在保留 Lab 5 全部字段初始化的基础上补齐 `rq`、`run_link`、`time_slice`、`lab6_run_pool`、`lab6_stride`、`lab6_priority`，使进程在进入运行队列之前就具有确定的调度状态；`interrupt_handler()` 是时钟中断的处理入口，负责维持时钟持续触发、统计节拍，并把每个节拍交给 `sched_class_proc_tick(current)`。前者决定进程能否被正确放入运行队列，后者决定时间片能否走完、重新调度能否被触发，是 RR 与 Stride 能够被真正驱动的前提。
- 需要处理的主要场景
    1. 内核启动创建 0 号 idleproc：`proc_init()` 调用 `alloc_proc()` 分配 PCB，清零后置 `PROC_UNINIT`、`pid = -1`、`need_resched = 0`、`pgdir = 0` 等字段，并把 `rq` 置 `NULL`、`run_link` 用 `list_init()` 初始化为自环、`time_slice`/`lab6_stride`/`lab6_priority` 置 0、`lab6_run_pool` 三个指针置 `NULL`；随后 `proc_init()` 再设置它的 pid、state、kstack、need_resched、name 并挂入 `proc_list`。
    2. fork 创建子进程：`do_fork()` 调用 `alloc_proc()` 取得空白 PCB，再依次设置 parent、内核栈、地址空间和 trapframe，分配 pid 并挂入哈希表与进程树，最后由 `wakeup_proc()` 完成第一次入队。`alloc_proc()` 不能提前把进程入队，不能把 state 改成 `PROC_RUNNABLE`，也不能分配 pid。
    3. 调度字段的初始值必须确定：`run_link` 必须是自环，否则调度类入队时的 `list_empty()` 断言会失败；`time_slice` 取 0，表示尚未分配，由 enqueue 补满 `max_time_slice`；`lab6_priority` 取 0 表示尚未通过 `lab6_set_priority()` 设置（Stride 在计算步长时按 1 处理）；`lab6_stride` 取 0；`lab6_run_pool` 是空斜堆节点。六个字段都要显式赋值，不能只依赖函数开头的 memset。
    4. 分配失败：`kmalloc()` 返回 `NULL` 时直接返回 `NULL`，`proc_init()` 会 panic，`do_fork()` 会让子进程创建失败并按 `-E_NO_MEM` 回滚；`alloc_proc()` 不做清理，也不产生任何全局副作用。
    5. 时钟中断（`IRQ_S_TIMER`）：先调用 `clock_set_next_event()` 重新设置下一次时钟事件，再递增 `ticks` 并按 `TICK_NUM` 输出统计、按 `SHUTDOWN_AFTER` 关机，最后在 `current` 非空时调用 `sched_class_proc_tick(current)`。RR/Stride 的 `proc_tick` 会把当前进程的 `time_slice` 减 1，减到 0 时置 `need_resched = 1`；`current` 为 idleproc 时由该接口直接置 `need_resched`。
    6. 其他中断原因：`IRQ_S_SOFT` 保持原有提示输出，`default` 打印 Unknown interrupt 与完整 trapframe；这两类分支都不能交付调度节拍，也不能在其中实现某种调度算法。
- 与其他模块的交互关系
    1. 与进程管理交互：`proc_init()` 与 `do_fork()` 是 `alloc_proc()` 的直接调用者；`alloc_proc()` 只完成内存分配与字段初始化，内核栈、地址空间、pid、进程树关系分别由 `setup_kstack()`、`copy_mm()`、`get_pid()`、`set_links()` 负责，本模块不修改 `proc_list`、`hash_list`、`nr_process`。
    2. 与调度框架交互：`alloc_proc()` 初始化的 `rq`、`run_link`、`time_slice`、`lab6_run_pool` 由 `sched_class` 的 enqueue/dequeue 使用；`interrupt_handler()` 通过 `sched_class_proc_tick()` 把节拍交给 `sched_class->proc_tick()`，由调度类自行处理时间片与 `need_resched`，中断处理不判断当前是 RR 还是 Stride，也不直接读写 `time_slice`、`need_resched`。
    3. 与 trap 机制交互：`trap()` 负责保存 `current->tf` 并把中断分发到 `interrupt_handler()`；本函数不修改 trapframe 的 gpr、status、epc、tval、cause，也不处理异常（异常由 `exception_handler()` 负责），返回后由 `trap()` 的出口统一决定是否调度。
    4. 与时钟驱动交互：`clock_set_next_event()` 与全局变量 `ticks` 由 `kern/driver/clock.c` 提供（`clock_init()` 将 ticks 清零），`print_ticks()` 与 `sbi_shutdown()` 沿用实验三的实现；`DEBUG_GRADE` 下 `print_ticks()` 内部会 panic 并打印 End of Test，属于评测预期行为。
    5. 与内存管理交互：`alloc_proc()` 通过 `kmalloc()` 分配 PCB；`pgdir` 保持 0 表示尚未建立独立页表，`proc_run()` 在切换时会回退到内核启动页表，本模块不改动这一约定。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

```markdown
一、任务一提示词：alloc_proc 的 Lab 6 更新
[PROMPT]
任务：修改 kern/process/proc.c，实现 Lab 6 更新后的 alloc_proc()。新函数写在 //lab6 function1-1 YOUR CODE update alloc_proc 标记行的下方；在完整保留 Lab 5 已有字段初始化的基础上，为调度器补充 rq、run_link、time_slice、lab6_run_pool、lab6_stride、lab6_priority 六个字段的初始化，使新建进程在进入调度框架之前具有确定的初始状态。
操作要求：你必须在项目中修改实际文件，而不是只在回答里展示代码。具体要求如下。
（1）标记行 //lab6 function1-1 YOUR CODE update alloc_proc（行尾有一个空格）必须逐字符保留，不得删除、改写、移动或覆盖；新函数的代码从它的下一行开始，不要重复写这行标记。
（2）原文件中的 alloc_proc 定义位于 //lab5 function2 [2411617] 之后，不在这个标记行下方。必须把这份旧定义整段删除——包括紧贴它的三行注释（//lab5 function2 [2411617]、// update alloc_proc、// alloc_proc - alloc a proc_struct and init all fields of proc_struct）——然后把完整的新函数写到标记行下方，保证全文件只有一份 alloc_proc 定义。
（3）除第（2）条要求删除的内容外，保留文件中的所有其他代码和注释；文件顶部 static struct proc_struct *alloc_proc(void); 的前置声明也保留不动。
（4）不要修改 struct proc_struct 的定义、不要新增字段、不要修改任何头文件；不要改动 proc_init()、do_fork()、copy_thread()、lab6_set_priority() 等与本次更新无关的函数。
极其重要：以下几点直接决定代码能否通过编译和运行测试。
1. Lab 5 的初始化一个都不能少：state 置 PROC_UNINIT，pid 置 -1，runs、kstack、need_resched、exit_code、wait_state 清零，parent、mm、tf、cptr、yptr、optr 置 NULL，pgdir 置 0，flags 清零，name 清空；kmalloc 失败的返回路径也保持原样。新函数是在这些语句之后追加 Lab 6 的六个字段，而不是重写它们。
2. 不能只靠 memset：函数开头已有 memset(proc, 0, sizeof(struct proc_struct))，但本任务要求把 rq、run_link、time_slice、lab6_run_pool、lab6_stride、lab6_priority 六个字段逐条显式赋值。省略这些语句、只留 memset，会被判定为没有完成任务。
3. run_link 必须是自环：用 list_init(&(proc->run_link)) 初始化，不能只把 prev/next 置 NULL。调度类在入队时会检查这个节点是否为空（list_empty 判断的是 next 是否指向自己），只置 NULL 会让入队断言失败，甚至解引用空指针。
4. 不要在这里入队：不要调用 wakeup_proc()、schedule() 或调度类的 enqueue，不要把 state 改成 PROC_RUNNABLE，不要把 rq 指向全局运行队列。新进程第一次入队发生在 do_fork() 末尾的 wakeup_proc()，时间片由调度类的 enqueue 补满。
5. 初始值取“空”而不是“满”：time_slice 置 0，表示尚未分配时间片；lab6_stride 置 0；lab6_priority 置 0，表示尚未通过 lab6_set_priority() 设置优先级（Stride 调度在计算步长时把 0 按 1 处理）。不要写 MAX_TIME_SLICE，不要写固定优先级，也不要写随机值。
6. 保持签名和文件风格：返回类型与函数名分两行书写，函数保持 static，参数为 void；不要留下两份 alloc_proc 定义，也不要在函数前后添加与本任务无关的代码。
输出要求：直接进行文件操作，给出修改后的完整 alloc_proc 函数。实现只依据下面 [RELY]、[GUARANTEE]、[SPECIFICATION] 中的信息，以工程中的真实代码为准；不要引入与本任务无关的功能，不要给出伪代码或标注“此处省略”的片段。

[RELY]
文件中的相关位置（行号为当前文件状态，仅供定位，以注释文本为准；标记行末尾有一个空格，不要改动这一行）：
kern/process/proc.c
  86   static struct proc_struct *alloc_proc(void);   // 前置声明，保留
  90   //lab6 function1-1 YOUR CODE update alloc_proc
  96   copy_thread(...)                               // 与本任务无关
 194   //lab5 function2 [2411617]                     // 从这里删到函数末尾
 195   // update alloc_proc
 196   // alloc_proc - alloc a proc_struct and ...
 197   static struct proc_struct *alloc_proc(void) { ... }
进程控制块（来自 kern/process/proc.h）：
#define PROC_NAME_LEN 15
#define MAX_PROCESS 4096
enum proc_state {
    PROC_UNINIT = 0, PROC_SLEEPING, PROC_RUNNABLE, PROC_ZOMBIE,
};
struct proc_struct {
    enum proc_state state;                  // 进程状态
    int pid;                                // 进程号
    int runs;                               // 已运行次数
    uintptr_t kstack;                       // 内核栈
    volatile bool need_resched;             // 是否需要重新调度
    struct proc_struct *parent;             // 父进程
    struct mm_struct *mm;                   // 内存管理结构
    struct context context;                 // 由 copy_thread 初始化
    struct trapframe *tf;                   // 中断帧
    uintptr_t pgdir;                        // 页表基址
    uint32_t flags;                         // 进程标志
    char name[PROC_NAME_LEN + 1];           // 进程名
    list_entry_t list_link;                 // 进程链表节点
    list_entry_t hash_link;                 // 哈希表节点
    int exit_code;                          // 退出码
    uint32_t wait_state;                    // 等待状态
    struct proc_struct *cptr, *yptr, *optr; // 进程树关系
    struct run_queue *rq;                   // Lab 6：运行队列
    list_entry_t run_link;                  // Lab 6：队列节点
    int time_slice;                         // Lab 6：剩余时间片
    skew_heap_entry_t lab6_run_pool;        // Lab 6：斜堆节点
    uint32_t lab6_stride;                   // Lab 6：Stride 值
    uint32_t lab6_priority;                 // Lab 6：优先级
};
相关类型与接口（来自 libs/list.h、libs/skew_heap.h、kern/mm/kmalloc.h、kern/schedule/sched.h）：
typedef struct list_entry list_entry_t;
static inline void list_init(list_entry_t *elm)
{
    elm->prev = elm->next = elm;
}
static inline bool list_empty(list_entry_t *list)
{
    return list->next == list;
}
struct skew_heap_entry {
    struct skew_heap_entry *parent, *left, *right;
};
typedef struct skew_heap_entry skew_heap_entry_t;
void *kmalloc(size_t n);    // 分配失败返回 NULL
void kfree(void *objp);
#define MAX_TIME_SLICE 5
struct run_queue {
    list_entry_t run_list;            // 可运行进程链表
    unsigned int proc_num;            // 进程数
    int max_time_slice;               // 时间片上限
    skew_heap_entry_t *lab6_run_pool; // 斜堆根节点
};
调用关系（来自 kern/process/proc.c、kern/schedule/sched.c）：
· proc_init() 用 alloc_proc() 创建 0 号 idleproc，随后直接设置它的 pid、state、kstack、need_resched、name，并把它挂到 proc_list 上。
· do_fork() 用 alloc_proc() 创建子进程，依次设置 parent、内核栈、地址空间和 trapframe，最后调用 wakeup_proc()。
· wakeup_proc() 在目标进程不是 current 时调用 sched_class_enqueue()，调度类这时才第一次读取 rq、run_link、time_slice、lab6_run_pool。
· alloc_proc() 返回 NULL 时，proc_init() 会 panic，do_fork() 会让子进程创建失败并返回 -E_NO_MEM；alloc_proc() 不需要做任何清理，后续失败路径的 kfree 由 do_fork() 负责。
现有实现（Lab 5 版本，函数体的每一行都要原样保留到新函数中）：
static struct proc_struct *
alloc_proc(void)
{
    struct proc_struct *proc = kmalloc(sizeof(struct proc_struct));
    if (proc != NULL)
    {
        memset(proc, 0, sizeof(struct proc_struct));
        proc->state = PROC_UNINIT;
        proc->pid = -1;
        proc->runs = 0;
        proc->kstack = 0;
        proc->need_resched = 0;
        proc->parent = NULL;
        proc->mm = NULL;
        proc->tf = NULL;
        proc->pgdir = 0;
        proc->flags = 0;
        memset(proc->name, 0, sizeof(proc->name));
        proc->exit_code = 0;
        proc->wait_state = 0;
        proc->cptr = proc->yptr = proc->optr = NULL;
    }
    return proc;
}

[GUARANTEE]
必须实现或修改的接口（全文件只允许一份定义）：
static struct proc_struct *alloc_proc(void);
必须删除的旧定义（kern/process/proc.c 第 194–220 行）：
//lab5 function2 [2411617]
// update alloc_proc
// alloc_proc - alloc a proc_struct and init all fields of proc_struct
static struct proc_struct *
alloc_proc(void)
{
    ...    // 整段删除，不要保留
}
新函数必须紧接在标记行下方，形式如下；不要在函数前面重复写标记行：
static struct proc_struct *
alloc_proc(void)
{
    ...    // 完整实现：Lab 5 全部初始化 + Lab 6 六个字段
}
你可以根据需要添加：本任务不需要新增辅助函数、宏或静态变量。如果确实添加，必须是 static、只在本文件内使用，并且不得改变 alloc_proc 的签名。

[SPECIFICATION]
## alloc_proc
Pre-Condition：
· 由 proc_init() 在创建 0 号 idleproc 时、或由 do_fork() 在创建子进程时调用，运行在单核内核上下文中，内核堆已经由 kmalloc_init() 初始化。
· 被创建的进程还没有 pid，没有进入 proc_list 与 hash_list，也没有加入任何运行队列；调用者不期望本函数完成这些工作。
· 不要求传入的内存已经清零。
Post-Condition：
· 分配成功时返回非空指针：内存已经清零，state 为 PROC_UNINIT，pid 为 -1，Lab 5 各字段为既定初值，六个 Lab 6 字段处于“空/未设置”状态——rq 为 NULL、run_link 为空链表节点（自环）、time_slice 为 0、lab6_run_pool 三个指针为 NULL、lab6_stride 为 0、lab6_priority 为 0。
· 分配失败时返回 NULL，且不产生任何全局副作用：proc_list、hash_list、nr_process、current、idleproc、initproc 都保持不变。
· 无论成功还是失败，函数都只做内存分配与字段初始化，不改变进程状态机，不触发调度。
Case 1：kmalloc(sizeof(struct proc_struct)) 返回非空指针。先把整块内存清零，再写入 Lab 5 的全部字段初值，最后追加 Lab 6 的六个调度字段初值，返回该指针。
Case 2：kmalloc 返回 NULL（内核堆耗尽）。没有可写的内存，直接返回 NULL；调用者 proc_init() 会 panic，do_fork() 会按 -E_NO_MEM 回滚。
Requirements：
· 必须保留 Lab 5 的每一条初始化语句及其语义：state、pid、runs、kstack、need_resched、parent、mm、tf、pgdir、flags、name、exit_code、wait_state、cptr/yptr/optr；其中 pgdir 仍为 0，表示尚未建立独立页表（proc_run 会回退到内核启动页表），不要改成别的值。
· 六个 Lab 6 字段必须逐条显式赋值，不能依赖 memset 的结果；run_link 必须初始化为自环。
· 本函数不分配内核栈、不建立页表、不设置进程名、不分配 pid、不把进程挂到任何链表上，也不调用 wakeup_proc() 或 schedule()。
· 不修改 struct proc_struct 和任何头文件，不修改其他函数。
```

```markdown
二、任务二提示词：interrupt_handler 的 Lab 6 更新
[PROMPT]
任务：修改 kern/trap/trap.c，实现 Lab 6 更新后的 interrupt_handler()。新函数写在 //lab6 function1-2 YOUR CODE update interrupt_handler 标记行的下方；在保留实验三时钟中断处理（重新设置下一次时钟事件、递增 ticks、每 TICK_NUM 次打印、达到上限后关机）的基础上，把每个时钟节拍交给当前调度类 sched_class_proc_tick(current)，使 RR 或 Stride 能够更新当前进程的时间片并设置 need_resched。
操作要求：你必须在项目中修改实际文件，而不是只在回答里展示代码。具体要求如下。
（1）标记行 //lab6 function1-2 YOUR CODE update interrupt_handler 必须逐字符保留，不得删除、改写、移动或覆盖；新函数从它的下一行开始，不要重复写这行标记。
（2）原 interrupt_handler 定义在当前文件第 113 行附近（位于 //lab3 function2 [2414113] 和 #define SHUTDOWN_AFTER 3 之后），不在标记行下方。删除这份旧定义及其上方的 /* interrupt_handler - 根据 Trap 原因分类处理中断 */ 注释，把完整的新函数写到标记行下方，全文件只保留一份定义。
（3）新函数需要使用 SHUTDOWN_AFTER，而这行宏目前位于旧函数上方、标记行下方。把 #define SHUTDOWN_AFTER 3 原样移到标记行下方、新函数上方（是移动不是复制，全文件只保留一处），宏的名字和值不要改。
（4）保留 //lab5 请补充你在lab5中的代码、//lab3 function2 [2414113] 两行注释，以及 instr_length()、void kernel_execve_ret(...) 声明在原位，不要删除、不要改写。
（5）不要改动 trap()、trap_dispatch()、exception_handler()、idt_init()、print_ticks()，也不要改动 kern/schedule/sched.c、sched.h、kern/driver/clock.c、kern/trap/trapentry.S。
极其重要：以下几点直接决定时钟中断能否驱动调度。
1. 节拍每次都要交付：sched_class_proc_tick(current) 必须放在 IRQ_S_TIMER 分支里，每次进入该分支执行一次；不能写进 if (++ticks % TICK_NUM == 0) 的代码块，否则每 100 个时钟中断才调度一次。也不能放进 default 或其他原因的分支。
2. current 必须先判空：启动早期、或 trap() 中 current == NULL 的分支下，current 可能为空；直接调用 sched_class_proc_tick(NULL) 会让调度类解引用空指针。写成 if (current != NULL) { sched_class_proc_tick(current); }。
3. 不要在这里实现调度：不要直接读写 current->time_slice、current->need_resched，不要调用 schedule()、proc_run()、RR_proc_tick()、stride_proc_tick()，也不要判断当前用的是哪一种调度算法。节拍统一交给 sched_class_proc_tick()，由它决定是走调度类的 proc_tick，还是给 idleproc 置 need_resched。
4. 时钟必须继续触发：clock_set_next_event() 在每次进入 IRQ_S_TIMER 时都要调用，且只调用一次，放在分支开头；漏掉它，时钟只响一次，系统在第一个时间片之后就不再调度。
5. 保留实验三的统计与关机逻辑：保留 ticks 递增、每 TICK_NUM 次调用 print_ticks() 以及 SHUTDOWN_AFTER 的关机判断；print_ticks() 内部 DEBUG_GRADE 的 EOT 属于 lab3 机制，本任务不要改动它。若 lab6 的 priority 测试被它按 100 tick 触发而截断，应在工程适配时把 EOT 推迟到测试结束之后（例如第 300 tick），而不是删掉统计或关机逻辑。
6. 其余分支原样保留：IRQ_S_SOFT 的 cprintf 和 default 分支的 Unknown interrupt 提示加 print_trapframe(tf) 不能删除、不能合并、不能加节拍交付。
输出要求：直接进行文件操作，给出修改后的完整 interrupt_handler 函数。实现只依据下面 [RELY]、[GUARANTEE]、[SPECIFICATION] 中的信息；不要引入与本任务无关的功能，不要给出伪代码或标注“此处省略”的片段。

[RELY]
文件中的相关位置（行号为当前文件状态，仅供定位，以注释文本为准）：
kern/trap/trap.c
  20   #define TICK_NUM 100
  22   static void print_ticks() { ... }                    // 可直接调用
  98   //lab6 function1-2 YOUR CODE update interrupt_handler
 100   void kernel_execve_ret(...);                         // 仅声明，保留
 103   //lab5 请补充你在lab5中的代码
 104   //lab3 function2 [2414113]
 105   #define SHUTDOWN_AFTER 3                             // 随新函数上移
 109   static inline int instr_length(...) { ... }          // 保留原位
 113   /* interrupt_handler - 根据 Trap 原因分类处理中断 */
 114   void interrupt_handler(struct trapframe *tf) { ... } // 整段删除
 142   void exception_handler(...) { ... }                  // 不要动
 186   void trap(...) { ... }                               // 不要动
trapframe（来自 kern/trap/trap.h）：
struct trapframe {
    struct pushregs gpr;     // 通用寄存器，本任务不使用
    uintptr_t status;        // sstatus
    uintptr_t epc;           // sepc
    uintptr_t tval;          // stval
    uintptr_t cause;         // scause，中断时最高位为 1
};
关键宏与外部符号（来自 kern/trap/trap.c、libs/riscv.h、kern/driver/clock.h、libs/sbi.h、kern/process/proc.h）：
#define TICK_NUM 100                 // 每 100 次时钟中断打印一次
#define IRQ_S_TIMER 5                // S 态时钟中断的原因号
#define IRQ_S_SOFT  1                // S 态软件中断的原因号
extern volatile size_t ticks;        // clock.c 定义，clock_init() 清零
void clock_set_next_event(void);     // 重新设置下一次时钟事件
static inline void sbi_shutdown(void);   // 关机（libs/sbi.h）
extern struct proc_struct *current;  // 当前进程（proc.h）
调度框架的节拍接口（来自 kern/schedule/sched.h、sched.c；已存在，不要修改）：
void
sched_class_proc_tick(struct proc_struct *proc)
{
    if (proc != idleproc)
    {
        // 调度类处理时间片：time_slice 减 1，减到 0 时置 need_resched
        sched_class->proc_tick(rq, proc);
    }
    else
    {
        // idleproc 不进入调度类，直接请求重新调度
        proc->need_resched = 1;
    }
}
也就是说，中断处理只负责把节拍递进去；时间片怎么算、什么时候该切换，由调度类和 trap() 的出口决定。
trap() 的统一出口（节选，已存在，不要修改）：
        if (!in_kernel)
        {
            if (current->flags & PF_EXITING)
            {
                do_exit(-E_KILLED);
            }
            if (current->need_resched)
            {
                schedule();          // 真正的切换发生在这里
            }
        }
现有实现（实验三版本；IRQ_S_TIMER 的计数、打印、关机逻辑要原样保留）：
/* interrupt_handler - 根据 Trap 原因分类处理中断 */
void interrupt_handler(struct trapframe *tf) {
    intptr_t cause = ((intptr_t)tf->cause << 1) >> 1;
    switch (cause) {
        case IRQ_S_TIMER:
            // 重新设置下一次时钟事件，保证时钟中断能够持续产生
            clock_set_next_event();
            // 每收到一次时钟中断 ticks 增加一次
            if (++ticks % TICK_NUM == 0) {
                // 达到 TICK_NUM 的整数倍时输出统计信息
                print_ticks();
                // 累计输出达到 SHUTDOWN_AFTER 次后执行系统关机
                if (ticks / TICK_NUM >= SHUTDOWN_AFTER) {
                    sbi_shutdown();
                }
            }
            break;
        case IRQ_S_SOFT:
            cprintf("Supervisor software interrupt\n");
            break;
        default:
            // 无法识别的中断：输出提示并打印完整 Trap frame 辅助调试
            cprintf("Unknown interrupt: cause %d\n", (int)cause);
            print_trapframe(tf);
            break;
    }
}

[GUARANTEE]
必须实现或修改的接口（全文件只允许一份定义）：
void interrupt_handler(struct trapframe *tf);
必须删除的旧定义（kern/trap/trap.c 第 113–139 行，含它上方的注释）：
/* interrupt_handler - 根据 Trap 原因分类处理中断 */
void interrupt_handler(struct trapframe *tf) {
    ...    // 整段删除，不要保留
}
必须移动的宏（全文件只保留一处，放在新函数之前）：
#define SHUTDOWN_AFTER 3
你可以根据需要添加：本任务不需要新增辅助函数、宏或静态变量；新函数也不要引入新的全局变量。

[SPECIFICATION]
## interrupt_handler
Pre-Condition：
· 由 trap_dispatch() 在中断路径上调用：tf->cause 的最高位为 1（scause 的中断位），其余位是中断原因号；tf 指向本次 trap 保存的 trapframe。
· 可能发生在用户态进程运行时（current 指向该进程），也可能发生在内核态代码运行时（current 仍指向被中断的进程）。
· 本工程的 sched_init() 在 proc_init() 之前完成，时钟中断在 proc_init() 之后才使能；但不能因此假设 current 一定非空，仍要按空指针可能的情况处理。
Post-Condition：
· IRQ_S_TIMER：下一次时钟事件已经重新设置（时钟会继续触发），ticks 恰好加 1；达到 TICK_NUM 的整数倍时已经输出统计信息，累计达到 SHUTDOWN_AFTER 次时已经关机；current 非空时，当前进程的调度节拍已经交给 sched_class_proc_tick() 处理——RR/Stride 的 proc_tick 会把 time_slice 减 1，减到 0 时置 need_resched = 1；current 为 idleproc 时 need_resched 被置 1。
· 其他中断原因：行为与实验三完全一致。
· 函数不切换进程、不修改 tf、没有返回值；是否需要真正调度，由 trap() 返回前的统一出口根据 need_resched 决定。
Case 1：cause == IRQ_S_TIMER，current != NULL。重新设置下一次时钟事件 → ticks 加 1，若为 TICK_NUM 的整数倍则输出统计并检查关机 → 调用 sched_class_proc_tick(current) → break。
Case 2：cause == IRQ_S_TIMER，current == NULL（时钟中断早于当前进程建立）。同样重新设置时钟事件、完成 ticks 统计，但跳过 sched_class_proc_tick()，不得解引用 current。
Case 3：cause == IRQ_S_SOFT。保持原有输出，不交付节拍。
Case 4：其他中断原因。保持原有 default 分支：打印 Unknown interrupt 与 trapframe；不要把这些原因当作时钟中断处理，也不要调用调度接口。
Requirements：
· clock_set_next_event() 每次进入 IRQ_S_TIMER 都调用且只调用一次，否则时钟中断只能触发一次，系统在第一个时间片之后就停止运转。
· sched_class_proc_tick(current) 在 IRQ_S_TIMER 分支内调用一次，放在原有 ticks 统计逻辑之后；必须在 current 非空时调用，并且不能放进 ticks % TICK_NUM 的条件里。
· ticks 的递增、TICK_NUM 统计、print_ticks()、SHUTDOWN_AFTER 关机判断必须保留原有语义和顺序；不要清零 ticks，不要改动 TICK_NUM。
· 不直接读写 current->time_slice 与 current->need_resched，不调用 schedule()、proc_run() 或具体调度算法函数，也不判断当前调度类。
· 保留 cause 的取值方式 ((intptr_t)tf->cause << 1) >> 1，不要把中断原因与异常原因混在一起处理。
· 不修改 tf 的任何字段（gpr、status、epc、tval、cause）；本函数没有返回值。
```

```markdown
附：生成后的检查清单
生成代码后按下面几项核对；不满足的项目应让 AI 重新修改，不要手工拼补。
1. 每个函数在全文件中只有一份定义，旧的 Lab 5、Lab 3 版本已经整段删除。
2. 两行 //lab6 标记逐字符未变，//lab6 function1-1 行尾的空格也还在。
3. alloc_proc 保留 Lab 5 全部初始化，六个 Lab 6 字段显式赋值，run_link 已初始化为自环。
4. interrupt_handler 每次 IRQ_S_TIMER 都调用 sched_class_proc_tick(current)，并有 current 判空；其余分支保持原样。
5. #define SHUTDOWN_AFTER 3 只出现一次，位于新函数之前；make 编译通过。
6. 完成模块二、三后，make grade 应输出 [Test RR Scheduler] PASS 与 [Test Stride Scheduler] PASS。
```

#### 实现迭代过程

本模块的实现经历了 1 次迭代，过程如下：

***

##### 第一次迭代

一次性生成，经代码审查后确认代码无误。

**最终结果：**

经过 1 次迭代，该模块最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

***

### 功能模块二：Round Robin 调度算法

**负责人：** 2411617-陈彦冰

#### 模块功能描述

**需要实现/修改的函数：**

```cpp
// kern/schedule/default_sched.c
static void RR_init(struct run_queue *rq);
static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *RR_pick_next(struct run_queue *rq);
static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);
```

**功能说明：**

- 该模块在整个系统中的作用
    - 模块一已经把调度框架改造成 `struct sched_class` 函数指针接口；模块二负责补齐这套接口里 RR 策略的具体实现，交付 5 个 `static` 函数和 1 个 `default_sched_class` 实例。`sched_init()` 把全局调度类指针指向它之后，系统就获得了“时间片轮转”这一具体调度行为：就绪进程按 FIFO 排成一条链表，轮流各运行一个时间片，实现基本的公平性与响应性。
- 需要处理的主要场景
    1. **启动初始化**：建立空运行队列，并把 `max_time_slice` 设为 `MAX_TIME_SLICE`（不能假设框架已设置）。
    2. **进程变为就绪时入队**：新建子进程、被 `wakeup_proc` 唤醒、主动 `yield` 或被抢占后重新入队，都追加到队尾；时间片非法时补满，合法时保留剩余配额。
    3. **调度点选进程**：空队列返回 NULL 交由框架回退 idleproc；非空返回队首，且必须是纯查询，不能提前摘链。
    4. **时钟中断节拍**：每个 tick 递减当前进程时间片，耗尽时置 `need_resched`，由 trap 返回路径触发下一轮调度；不在此处补满时间片。
    5. **进程离开运行队列**：退出或阻塞时由框架调用出队，摘链并把 `run_link` 恢复为自环。
    6. **错误防御**：重复入队、空队列/错误队列出队都以断言暴露，而不是静默破坏队列。
- 与其他模块的交互关系
    1. **与模块一（`sched.c` 调度框架）**：框架通过 `sched_class_*` 包装函数调用本模块；框架负责加锁、过滤 idleproc、把 current 重新入队，并遵守“pick_next 选中后立即 dequeue”的契约，本模块只需与之配合。
    2. **与进程模块（`proc_struct`）**：只读写 `run_link`、`time_slice`、`need_resched`、`rq` 四个调度字段，不修改 `state`、`mm`、`context` 等，也不依赖 `current/idleproc/proc_list`。
    3. **与中断/陷入模块（`trap.c`）**：时钟中断经 `sched_class_proc_tick` 走到 `RR_proc_tick`，再通过 `need_resched` 把“时间片耗尽”这一事件传回调度主流程。
    4. **与模块三（Stride）**：两者是同一 `sched_class` 接口下的平行策略，通过 `default_sched.h` 的 extern 声明共存，RR 完全不访问 `lab6_run_pool/lab6_stride/lab6_priority`。
    5. **与基础库和测试**：仅使用 `list`、`assert`、`le2proc` 原语；评测在 `sched_init()` 中用栈上 mock `run_queue`/`proc` 直接调用，因此实现不依赖任何全局状态，也不按 mock 进程的 `state=0` 做过滤。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

```markdown
Lab6 功能模块二：Round Robin（时间片轮转）调度器实现


一、Prompt 任务说明

1.1 背景与目标
你正在为 ucore/RISC-V 教学内核实现 Lab6 的功能模块二：Round Robin（RR）调度算法。
通用调度框架已经存在（kern/schedule/sched.c、kern/schedule/sched.h），它通过
struct sched_class 的函数指针把“调度策略”和“调度主流程”解耦。你的任务是实现完整
的 RR 调度类，使框架不需要了解 RR 的内部数据结构，就能完成运行队列初始化、进程
入队/出队、选择下一进程和时钟节拍处理。

1.2 修改位置与交付物
只允许修改：kern/schedule/default_sched.c。
只允许写入位置：文件末尾的
    //lab6 function2 YOUR CODE
标记之后。该标记行必须保留，不要删除、改写或移动它。
保留文件顶部现有的全部 #include，不新增、不删除、不调整顺序。
交付 5 个 static 调度函数和 1 个 struct sched_class 实例 default_sched_class。
代码必须可以直接编译；不要输出伪代码、TODO、“其余同理”或省略号。
输出顺序：先给出一个从 //lab6 function2 YOUR CODE 标记之后开始的完整 C 代码块
（不要重复文件顶部已有的 #include，也不要删除标记行），再用不超过 10 行说明每个
函数如何满足第四节的验收点。

1.3 可修改范围
default_sched.c 中 //lab6 function2 YOUR CODE 标记之后的新增代码（标记行保留）。
如确有必要，可在同一文件内添加 static 辅助函数；本任务不需要辅助函数。
不允许引入任何全局变量、静态可变状态或新的数据结构。

1.4 不可修改范围（硬约束）
1. 不得修改 kern/schedule/sched.c、kern/schedule/sched.h、
   kern/schedule/default_sched.h、kern/process/proc.h、kern/process/proc.c、
   kern/trap/trap.c、Makefile、tools/ 和 user/ 下的任何文件。
2. 不得修改或重新定义 struct sched_class、struct run_queue、struct proc_struct
   的任何字段；不得修改 MAX_TIME_SLICE。
3. 不得修改 default_sched.h 中 default_sched_class / stride_sched_class 的 extern
   声明；不得定义 stride_sched_class；不得实现任何 Stride 逻辑；不得修改
   default_sched_stride.c。
4. 不得访问或修改 lab6_run_pool、lab6_stride、lab6_priority；RR 调度不感知优先级，
   也不使用斜堆。
5. 不得依赖 current、idleproc、proc_list，或 sched.c 内部的静态 sched_class / rq
   等全局变量。所有状态必须来自参数 rq 和 proc。评测会在 sched_init() 中、
   proc_init() 之前，用栈上的 mock run_queue 和 mock proc 直接调用本模块。
6. 不得在函数内打印、睡眠、动态分配内存、开关中断或调用 schedule()。
7. 不得修改 proc 的非调度字段（state、list_link、hash_link、pid、mm、context、tf
   等）；不得按 proc->state 做过滤或断言（mock 进程的 state 为 0）。
8. 不得把进程“提前”放入运行队列：只有 RR_enqueue 被调用时才入队。
9. 不得导出除 default_sched_class 之外的非 static 符号；五个 RR 函数必须是 static。
10. 框架已经在 sched_class_enqueue() 和 sched_class_proc_tick() 中过滤 idleproc，
    本模块不得重复判断 idleproc，也不得对 idleproc 做特殊处理。

1.5 输出与验证要求
必须通过 tools/test_lab6.c 中 test_lab6_rr_scheduler() 的全部断言；评测脚本的
成功标志是内核输出：[Test RR Scheduler] PASS。
完整 make grade 的注入会同时调用 RR 和 Stride 测试；stride_sched_class 由模块三
提供。若当前树尚未实现模块三，链接失败不属于本任务；不要定义 stride_sched_class，
也不要用 stub 或修改测试绕过。本任务只保证 default_sched.c 的 RR 类正确；可先用
普通 make + QEMU 验证 RR 行为，完整 grade 等模块三补齐后再跑。
必须能被现有 Makefile 以 -std=gnu99 -Wall 编译，不得引入编译错误。
不得通过修改测试、框架或头文件来“通过”测试。
生成后逐条自检第四节的验收点，尤其是：
  (1) RR_init 必须自己设置 max_time_slice；
  (2) RR_pick_next 不得修改队列；
  (3) RR_enqueue 不得按 state 过滤；
  (4) RR_proc_tick 不得把 time_slice 重置为 max_time_slice。

1.6 工程语义
沿用 ucore 既有命名、注释风格和调用约定。
只使用框架已有的 list、assert、le2proc 等原语。
不引入第三方库、新抽象、新文件，不改变任何已有函数的行为。


二、Rely 依赖说明

以下是实现本模块所需的最小依赖集合，不要自行扩展或修改。

2.1 调度类与运行队列（kern/schedule/sched.h）

    #define MAX_TIME_SLICE 5

    struct sched_class {
        const char *name;
        void (*init)(struct run_queue *rq);
        void (*enqueue)(struct run_queue *rq, struct proc_struct *proc);
        void (*dequeue)(struct run_queue *rq, struct proc_struct *proc);
        struct proc_struct *(*pick_next)(struct run_queue *rq);
        void (*proc_tick)(struct run_queue *rq, struct proc_struct *proc);
    };

    struct run_queue {
        list_entry_t run_list;
        unsigned int proc_num;
        int max_time_slice;
        skew_heap_entry_t *lab6_run_pool;   // Stride 专用，RR 不得访问
    };

2.2 进程控制块相关字段（kern/process/proc.h）

    volatile bool need_resched;
    struct run_queue *rq;
    list_entry_t run_link;
    int time_slice;

    skew_heap_entry_t lab6_run_pool;  // RR 不得访问
    uint32_t lab6_stride;             // RR 不得访问
    uint32_t lab6_priority;           // RR 不得访问

    #define le2proc(le, member) to_struct((le), struct proc_struct, member)

2.3 链表与断言原语（libs/list.h、kern/debug/assert.h）

list_init(e)：e->prev = e->next = e。
list_empty(l)：返回 l->next == l。
list_add_before(listelm, elm)：把 elm 插入到 listelm 之前。
  当 listelm = &rq->run_list 时，该操作等价于把 elm 追加到队尾。
list_del_init(e)：把 e 从链表摘除，并把 e 重新初始化为自环。
list_next(e)：返回 e->next。
assert(cond)：cond 为假时触发内核 panic。

2.4 框架调用契约（只读，不要修改框架）

sched_init()：选择 sched_class = &default_sched_class，令 rq = &__rq 并设置
  rq->max_time_slice = MAX_TIME_SLICE，然后调用 sched_class->init(rq)。
wakeup_proc()：仅当进程由非 RUNNABLE 变为 RUNNABLE 且 proc != current 时，
  调用 sched_class_enqueue() 入队；已经是 RUNNABLE 的进程只 warn，不会重复入队。
  idleproc 由 sched_class_enqueue() 过滤。
时钟中断：调用 sched_class_proc_tick(current)，最终调用
  sched_class->proc_tick(rq, current)；idleproc 由框架直接置 need_resched。
调度主流程的契约：pick_next() 只“窥视”队首，不摘链；框架在选中非 NULL 的
  下一进程后调用 dequeue() 将其摘除，然后运行该进程。因此运行中的进程不在运行
  队列里；进程再次被抢占或主动让出时，由框架重新 enqueue。

2.5 评测环境事实（tools/test_lab6.c）

test_lab6_rr_scheduler() 在 sched_init() 末尾被注入执行，此时 proc_init() 尚未
  运行，current/idleproc/proc_list 都不可依赖。
它用 memset 0 的栈上 run_queue 调用 default_sched_class.init()，随后断言
  proc_num == 0 且 max_time_slice == MAX_TIME_SLICE。
mock proc 由 memset 0 得到，仅执行 list_init(run_link)、time_slice = 0、
  pid = 100；它的 state 为 0（不是 PROC_RUNNABLE），因此不能按 state 过滤或断言。
测试顺序是：init → enqueue → pick_next → proc_tick → dequeue。pick_next 之后
  仍要对同一个 proc 执行 dequeue，所以 pick_next 必须是纯查询，不能提前摘链。


三、Guarantee 接口清单

必须交付以下符号和定义，名称、签名不可改：

    static void RR_init(struct run_queue *rq);
    static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);
    static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);
    static struct proc_struct *RR_pick_next(struct run_queue *rq);
    static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);

    struct sched_class default_sched_class = {
        .name = "RR_scheduler",
        .init = RR_init,
        .enqueue = RR_enqueue,
        .dequeue = RR_dequeue,
        .pick_next = RR_pick_next,
        .proc_tick = RR_proc_tick,
    };

default_sched_class 必须是外部链接（非 static），与 default_sched.h 中的
  extern struct sched_class default_sched_class; 一致。
name 必须严格等于字符串 "RR_scheduler"（测试用 strcmp 比较）。
五个函数必须是 static；允许添加文件内 static 辅助函数，但本任务不需要。
不得定义 stride_sched_class，不得导出其他非 static 符号。
rq 参数在 RR_proc_tick 中可以未使用；项目已开启 -Wno-unused，不要为了消除
  未使用参数而添加无意义操作。


四、Specification 行为规格

4.1 RR_init(struct run_queue *rq)

前置：rq 有效；内存可能全 0；不依赖任何进程或全局状态。

后置（按顺序）：
1. list_init(&rq->run_list)，使 run_list 成为空的双向循环链表：
   rq->run_list.next == rq->run_list.prev == &rq->run_list。
2. rq->proc_num = 0。
3. rq->max_time_slice = MAX_TIME_SLICE。
   必须由 RR_init 自己设置，不能假设 sched_init() 已经设置；单元测试对 memset 0
   的 rq 直接调用 init 并断言此值。
4. 不访问 lab6_run_pool；不遍历、不修改任何 proc。

分支：无。sched_init() 在启动时调用一次；评测还会对局部 mock rq 再调用一次。
两者都从空队列开始，不要求处理“初始化非空队列”的语义。

验收：tools/test_lab6.c:29-32（init 后 proc_num == 0、max_time_slice == 5）。

4.2 RR_enqueue(struct run_queue *rq, struct proc_struct *proc)

前置：rq、proc 有效；proc->run_link 已初始化且当前不在任何队列中；调用方已持有
运行队列锁（由框架保证）。

步骤与后置（顺序不可颠倒）：
1. assert(list_empty(&proc->run_link))。
   若失败说明重复入队，必须让断言暴露问题，禁止静默重复插入。
2. list_add_before(&rq->run_list, &proc->run_link)。
   run_list 是哨兵，队首是 list_next(&rq->run_list)，因此该操作把进程追加到队尾，
   保证 FIFO 语义。
3. proc->rq = rq。
4. 时间片修正：
   若 proc->time_slice <= 0 或 proc->time_slice > rq->max_time_slice，
     则 proc->time_slice = rq->max_time_slice；
   若 0 < proc->time_slice <= rq->max_time_slice，保留原值。
     不得无条件重置，否则被抢占或主动 yield 后重新入队的进程会丢失剩余时间片。
5. rq->proc_num++。

不变量：run_link 恰好链接一次；rq->proc_num 等于链表中进程数；
1 <= proc->time_slice <= rq->max_time_slice。

禁止：
修改 proc->state；
按 proc->state 过滤或断言；
重复插入；
访问 lab6_run_pool、lab6_stride、lab6_priority。

分支验收：
time_slice == 0 → 变为 MAX_TIME_SLICE（tools/test_lab6.c:41-43 的 mock 即此情形）；
time_slice > max_time_slice → 修正为 max_time_slice；
0 < time_slice <= max_time_slice → 保留原值；
重复入队 → assert(list_empty(...)) 失败。

4.3 RR_dequeue(struct run_queue *rq, struct proc_struct *proc)

前置：
assert(!list_empty(&proc->run_link) && proc->rq == rq)；
用于防御空队列、错误队列和重复出队。

步骤与后置：
1. list_del_init(&proc->run_link)；
   必须使用 list_del_init，不能使用 list_del，因为出队后 run_link 要恢复为自环。
2. rq->proc_num--。

不变量：出队后 run_link 不属于任何链表；proc_num 恰好减 1；不得让 run_link 保持
悬空或未初始化状态；不得修改 proc->time_slice、need_resched、state。

说明：enqueue 时绑定 proc->rq = rq；dequeue 时先用 proc->rq == rq 做一致性断言，
再摘链。本实验的参考 RR 实现保持 proc->rq 不变（不要求清空）；出队后不得再依赖
该字段，下一次 enqueue 会重新绑定。

验收：tools/test_lab6.c:54-55（dequeue 后 proc_num 从 1 变为 0）。

4.4 RR_pick_next(struct run_queue *rq)

前置：rq 有效。

行为：纯查询，不得修改任何状态。
1. 若 list_empty(&rq->run_list)，返回 NULL。
2. 否则取 le = list_next(&rq->run_list)（队首），返回 le2proc(le, run_link)。

后置：run_list、run_link、proc_num、proc->rq、time_slice、need_resched 全部保持
不变；被选中的进程仍留在队列中，由框架随后调用 dequeue 摘除。

禁止：
在 pick_next 内出队或调用 list_del/list_del_init；
修改 time_slice、need_resched、proc_num；
按 proc->state 过滤（mock 进程 state = 0，也必须能被选中）。

分支验收：
空队列 → 返回 NULL，框架据此回退到 idleproc；
非空队列 → 返回队首，且随后对同一进程的 dequeue 必须成功
  （tools/test_lab6.c:45-46 与 54-55 连起来验证了“pick_next 未提前摘链”）。

4.5 RR_proc_tick(struct run_queue *rq, struct proc_struct *proc)

前置：proc 是当前运行的进程；rq 有效；框架在每个时钟中断调用一次。

行为与后置：
1. 若 proc->time_slice > 0，则 proc->time_slice--。
2. 若 proc->time_slice == 0，则 proc->need_resched = 1。
3. 防御性处理非法负值：若进入时 proc->time_slice <= 0，则将其钳到 0，并置
   need_resched = 1；不得产生负数或无符号下溢。

不变量：
time_slice 不会变成负数；
时间片未耗尽时不置 need_resched；
不修改运行队列、run_link、proc_num、proc->rq；
不得把 time_slice 重置为 max_time_slice；重置发生在下一次 enqueue；
rq 参数可以不使用，不要为未使用参数添加无意义代码。

验收：tools/test_lab6.c:48-52（time_slice 1 → 0，need_resched 0 → 1）。

4.6 default_sched_class 实例

必须严格按以下内容定义，不得改名字符串，不得遗漏字段：

    struct sched_class default_sched_class = {
        .name = "RR_scheduler",
        .init = RR_init,
        .enqueue = RR_enqueue,
        .dequeue = RR_dequeue,
        .pick_next = RR_pick_next,
        .proc_tick = RR_proc_tick,
    };

后置：
五个函数指针均非 NULL；
name 可由 strcmp 与 "RR_scheduler" 比较相等；
default_sched_class 具有外部链接，与 default_sched.h 的 extern 声明一致。

验收：tools/test_lab6.c:19-25。

4.7 验证映射表

V1：name 非 NULL 且等于 "RR_scheduler"；5 个函数指针非 NULL
    对应测试：tools/test_lab6.c:19-25
V2：对 memset 0 的 run_queue 调用 init 后：proc_num == 0，max_time_slice == MAX_TIME_SLICE
    对应测试：tools/test_lab6.c:29-32
V3：time_slice == 0 的 mock 进程 enqueue 后：proc_num == 1，time_slice == MAX_TIME_SLICE
    对应测试：tools/test_lab6.c:41-43
V4：enqueue 后 pick_next 返回该进程（pid 100），且队列未被修改（随后 dequeue 成功）
    对应测试：tools/test_lab6.c:45-46、54-55
V5：time_slice == 1 时 proc_tick 后：time_slice == 0，need_resched == 1
    对应测试：tools/test_lab6.c:48-52
V6：dequeue 后 proc_num == 0，run_link 已摘链并自环
    对应测试：tools/test_lab6.c:54-55
V7：正常 make 编译通过；模块三补齐后完整 make grade 输出 [Test RR Scheduler] PASS
    对应测试：tools/grade.sh:335-336（以检查项字符串为准）
V8：手工自检：A、B 依次入队，pick_next 先返回 A，dequeue A 后 pick_next 返回 B（FIFO）；空队列 pick_next 返回 NULL
    对应测试：用同一 class 接口直接验证，不改测试文件
V9：手工自检：同一进程重复 enqueue 触发 assert(list_empty(run_link))；空队/错队 dequeue 触发断言
    对应测试：同上
```

#### 实现迭代过程

本模块的实现经历了 1 次迭代，过程如下：

***

##### 第一次迭代

一次性生成，经代码审查后确认生成无误

**最终结果：**

经过 1 次迭代，该模块最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

***

### 功能模块三：Stride Scheduling 调度算法

**负责人：** 2414113-焦程远

#### 模块功能描述

**需要实现/修改的函数：**

```c
static int proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);
```

**功能说明：**

- 该模块在整个系统中的作用
  - 模块三在 `kern/schedule/default_sched_stride.c` 中实现 Stride 调度类，并通过 `stride_sched_class` 接入通用调度框架。它把运行队列从“链表”换成“以 `lab6_stride` 为键的斜堆”，每次选择 stride 最小的进程运行，并在选中后给它累加 `pass = BIG_STRIDE / lab6_priority`，使每个进程长期获得的 CPU 时间与其优先级成正比。与 RR 相比，它不改变框架的调用流程，只替换运行队列的组织方式和“选谁”的规则；框架仍通过 `sched_class` 的五个函数指针调用它，因此本模块不改 `schedule()`、`wakeup_proc()` 和中断处理。

- 需要处理的主要场景
  1. 初始化（`stride_init`）：`list_init` 清空 `run_list`，`lab6_run_pool = NULL`，`proc_num = 0`，并显式设置 `max_time_slice = MAX_TIME_SLICE`（单元测试会对全 0 的局部 `run_queue` 直接调用本函数）。
  2. 入队（`stride_enqueue`）：先断言 `lab6_run_pool` 的三个指针为空（防止重复入队），时间片非法（`<= 0` 或超过上限）时补满 `max_time_slice`，再用 `skew_heap_insert` 插入斜堆，最后设置 `proc->rq = rq`、`proc_num++`。
  3. 出队（`stride_dequeue`）：断言进程确实属于本队列，`skew_heap_remove` 摘除后用 `skew_heap_init` 复位该节点，再 `proc_num--`。复位这一步不能省：`skew_heap_remove` 不会清理节点自身，不清理会导致同一进程下次入队时断言失败（priority 场景必现）。
  4. 选择下一个（`stride_pick_next`）：斜堆为空返回 `NULL`；否则堆顶即 `lab6_stride` 最小的进程，取它的 `lab6_priority`，为 0 时按 1 兜底避免除零，累加 `BIG_STRIDE / priority` 后返回。本函数只“选并更新 stride”，不摘链，摘链由框架随后调用 `stride_dequeue` 完成。
  5. 时钟节拍（`stride_proc_tick`）：`time_slice` 减 1，减到 0（或遇到非法负值归零）时置 `need_resched`；不在这里补满时间片，补满发生在下一次入队。
  6. 比较函数（`proc_stride_comp_f`）：把两个 stride 的差值转成 `int32_t` 再比较，使 32 位无符号整数溢出后仍能得到正确的大小关系；配合 `BIG_STRIDE = 0x7FFFFFFF`，保证任意时刻 stride 之差落在 `int32_t` 可表示范围内。
   7. 注册（`stride_sched_class`）：用 `.name = "stride_scheduler"` 和五个函数指针组成全局 `struct sched_class` 实例，在 `sched_init()` 中把 `sched_class` 指向它即完成切换。

- 与其他模块的交互关系
  1. 与调度框架交互：`sched.c` 只通过 `sched_class` 指针调用 `init/enqueue/dequeue/pick_next/proc_tick`；`pick_next` 返回后由 `schedule()` 调用 `dequeue` 摘链，`runs++` 与 `proc_run`/`switch_to` 也由框架完成，本模块不直接切换进程、不调用 `schedule()`。
  2. 与进程管理交互：使用 `proc_struct` 中的 `lab6_run_pool`（斜堆节点）、`lab6_stride`、`lab6_priority`、`time_slice`、`rq`；这些字段由 `alloc_proc()` 初始化，`lab6_priority` 由 `sys_lab6_set_priority` → `lab6_set_priority()` 设置，本模块只读取和累加，不修改优先级本身。
  3. 与数据结构交互：依赖 `libs/skew_heap.h` 的 `skew_heap_insert`、`skew_heap_remove`、`skew_heap_merge`、`skew_heap_init`，斜堆的最小堆性质完全由比较函数决定，因此比较函数必须自行处理溢出。
  4. 与时钟中断交互：`proc_tick` 由 `sched_class_proc_tick()` 在 `IRQ_S_TIMER` 中调用，只负责扣时间片和置 `need_resched`，真正的切换在 `trap()` 返回用户态前由 `schedule()` 完成。
  5. 与 RR 调度类交互：两者共用同一个 `run_queue` 和同一批进程，但 RR 用 `run_link`、Stride 用 `lab6_run_pool`，互不干扰；切换算法只需在 `sched_init()` 中改一行指针，`schedule()` 与中断处理无需改动。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

```markdown
[PROMPT]
需要完成实验六的 Stride 调度算法：在kern/schedule/default_sched_stride.c中标有
//lab6 function3 YOUR CODE的位置，用斜堆优先队列实现完整的 Stride 调度类，
并在kern/schedule/sched.c的sched_init()中把当前调度类切换为 Stride。

[RELY]
struct sched_class（name/init/enqueue/dequeue/pick_next/proc_tick 函数指针）、
struct run_queue（run_list/proc_num/max_time_slice/lab6_run_pool）、
struct proc_struct（rq/run_link/time_slice/need_resched/lab6_run_pool/lab6_stride/lab6_priority）、
skew_heap_entry_t 与 `skew_heap_init()/skew_heap_insert()/skew_heap_remove()`、
compare_f、le2proc()、list_init()/list_empty()、assert()、MAX_TIME_SLICE、
default_sched.h 中已声明的 default_sched_class 与 stride_sched_class、
kern/schedule/sched.c 中的 sched_init()。

[GUARANTEE]
必须在 default_sched_stride.c 中实现以下 6 个函数，并定义调度类实例：
static int  proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);
struct sched_class stride_sched_class = { .name = "stride_scheduler", ... };

约束与保证：
1. stride_sched_class.name 必须是字符串 "stride_scheduler"，五个函数指针全部非空
   （tools/test_lab6.c 会断言 name 与指针，评测输出 [Test Stride Scheduler] PASS）。
2. 步长pass = BIG_STRIDE / priority，BIG_STRIDE 取 0x7FFFFFFF；
   priority 为 0 时必须按 1 处理，绝不能拿 0 做除数（现有 alloc_proc() 把
   lab6_priority 初始化为 0，这是必须处理的真实隐患）。
3. 比较函数必须处理 32 位无符号溢出：返回 (int)(a->lab6_stride - b->lab6_stride)，
   不能直接比较两个 uint32_t。
4. stride_init()：初始化 rq->run_list 为空链表，rq->lab6_run_pool = NULL，
   rq->proc_num = 0，并设置 rq->max_time_slice = MAX_TIME_SLICE
   （单元测试对 memset 0 的局部 run_queue 直接调用本函数）。
5. stride_enqueue()：断言 proc->lab6_run_pool 尚未入堆；time_slice <= 0 或
   超过 max_time_slice 时重置为 max_time_slice；调用 skew_heap_insert() 入堆；
   设置 proc->rq = rq；rq->proc_num++。
6. stride_dequeue()：断言进程确实在本运行队列中；调用 skew_heap_remove() 摘除；
   rq->proc_num--；不得破坏 lab6_run_pool 节点的可复用性。
7. stride_pick_next()：rq->lab6_run_pool == NULL 时返回 NULL；
   否则取堆顶节点，用 le2proc() 反查进程，执行
   proc->lab6_stride += BIG_STRIDE / (proc->lab6_priority ? proc->lab6_priority : 1)
   后返回该进程（只更新、不摘除，摘除由框架调用 dequeue 完成）。
8. stride_proc_tick()：time_slice > 0 时减 1；等于 0 时设置 proc->need_resched = 1；
   不负责补充时间片（补充在下次 enqueue）。
9. sched_init() 中 sched_class = &default_sched_class; 改为 &stride_sched_class;，
   其余代码不动。
10. 不得修改函数签名；保留 //lab6 function3 注释，把 YOUR CODE 替换为学号 2414113；
    除上述两个文件外不改动其他源文件。
11. 测试过程中要注意终端状态，不能随便开大量终端，不要使用VSCode的任务，如果发现终端卡死，应终止该终端进程。执行长时间指令必须设置约束时间，或者用另一个终端监控其状态，不允许无限运行。

[SPECIFICATION]
Stride 调度行为规格：

- 每个可运行进程维护 lab6_stride（已消耗的调度权）与 pass（每次被调度后 stride 的增量）。
- 每次调度选择当前 stride 最小的进程运行；运行后 stride += BIG_STRIDE / priority，
  因此经过足够多轮次后，各进程获得的 CPU 时间片数与 priority 成正比。
- 单次连续运行上限为 rq->max_time_slice 个时钟节拍；时间片耗尽由 proc_tick
  置 need_resched，trap 返回用户态前统一调用 schedule() 完成切换。
- 运行队列用斜堆组织，堆顶即 stride 最小者；lab6_run_pool 是进程在堆中的节点，
  rq->lab6_run_pool 是堆根指针。
- 空队列、重复入队、重复出队、priority 为 0、stride 溢出都属必须显式处理的边界情况。
- 输出侧：make grade 应依次出现 sched class: stride_scheduler、
  [Test RR Scheduler] PASS、[Test Stride Scheduler] PASS、
  set priority to 5/4/3/2/1、all user-mode processes have quit.、
  init check memory pass.，总分 60/60。

[VERIFY]

1. make 编译无 error、无新增 warning；
2. make grade（或等价注入 `tools/test_lab6.c` 后运行 priority 程序）总分 60/60；
3. priority 程序中 5 个不同优先级子进程的完成顺序/耗时与优先级大致成比例；
4. 切回 RR（sched_init 临时改回 default_sched_class）仍能编译并通过 RR 测试，
   证明两个调度类互不干扰。
```

#### 实现迭代过程

本模块的实现经历了 3 次迭代，遇到bug和解决过程如下：

***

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

**最终结果：**

经过 3 次迭代，该模块最终：

- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

***

### 模块一理解练习：理解调度器框架的实现

**负责人：** 2413094-卢思齐

题目如下

```markdown
本任务用于理解 ucore 如何把通用调度流程与具体调度策略分开。请仔细阅读调度器框架的实现，并在实验报告中分别完成以下分析：

· 调度类结构体分析：解释 struct sched_class 中每个函数指针的作用和调用时机，并分析为什么需要使用函数指针组织这些调度接口，而不是直接实现固定的调度函数。
· 运行队列结构体分析：比较 lab5 和 lab6 中 struct run_queue 的差异，说明为什么 lab6 的运行队列需要同时支持链表和斜堆两种数据结构。
· 调度器框架函数分析：分析 sched_init()、wakeup_proc() 和 schedule() 在 lab6 中的实现变化，说明这些函数如何与具体的调度算法解耦。
· 调度类初始化流程：描述从内核启动到调度器初始化完成的完整流程，并分析 default_sched_class 如何与调度器框架建立关联。
· 进程调度流程：绘制完整的进程调度流程图，包括时钟中断触发、proc_tick 被调用、schedule() 执行以及调度类各接口的调用顺序，并解释 need_resched 标志在调度过程中的作用。
· 调度算法切换机制：分析添加新的调度算法（如 Stride）时需要修改哪些代码，并说明当前的框架设计为什么便于切换调度算法。
```

回答：

**问题1：调度类结构体分析**

- `name`：调度类名字，`sched_init()` 结束时打印，用来确认当前生效的算法。
- `init(rq)`：`sched_init()` 启动时调用一次，初始化运行队列：链表头、`proc_num`、`max_time_slice`、`lab6_run_pool`。
- `enqueue(rq, proc)`：`wakeup_proc()` 把非当前进程唤醒为 RUNNABLE 时调用；`schedule()` 中当前进程仍 RUNNABLE、需要放回队列时也调用一次。
- `pick_next(rq)`：`schedule()` 在入队之后调用，返回下一个进程；空队列返回 `NULL`，由框架退回 `idleproc`。
- `dequeue(rq, proc)`：`schedule()` 选中 `next` 之后调用，把 `next` 从队列取出。
- `proc_tick(rq, proc)`：每个时钟中断经 `sched_class_proc_tick()` 调用，扣 `time_slice`，减到 0 置 `need_resched`。
- 为什么用函数指针：

a. 机制与策略分离：`sched.c` 只负责“何时调用”，算法只管“怎么选”。

b. 切换成本低：换算法只改 `sched_class` 一个指针，`schedule()`、`wakeup_proc()` 和中断路径都不动。

c. 可扩展：新算法只新增一个实例，不必在框架里加 `if/else` 分支。

d. 便于单测：`test_lab6` 可以直接调用某个类的接口验证，不用跑完整系统。

**问题2：运行队列结构体分析**

- lab5：没有 `run_queue`。进程集合就是全局 `proc_list`，`schedule()` 从 `current` 的下一个节点开始线性扫描，找到 RUNNABLE 就切换；时间片也不单独维护，`trap.c` 每 `TICK_NUM` 直接置 `need_resched`。
- lab6：新增 `struct run_queue { run_list; proc_num; max_time_slice; lab6_run_pool; }`，作为调度类私有的容器，全局只有一个 `__rq`。
- 为什么同时要链表和斜堆：

a. RR 用链表：`list_add_before` 入队、`list_next` 取队首，都是 O(1)。

b. Stride 用斜堆：每次取 `lab6_stride` 最小的进程，插入/删除 O(log n)，比链表扫描 O(n) 快。

c. 两种结构对应 `proc_struct` 里的两个节点 `run_link` 与 `lab6_run_pool`，同一批进程、同一个 `run_queue`，换算法不用改框架结构。

**问题3：`sched_init()`、`wakeup_proc()`、`schedule()` 在 lab6 中的变化**

- `sched_init()`：lab5 只做 `list_init(&timer_list)`；lab6 增加选类与建队列——`sched_class = &stride_sched_class`（当前代码，用 RR 时是 `&default_sched_class`）、`rq = &__rq`、`rq->max_time_slice = MAX_TIME_SLICE`、`sched_class->init(rq)`，最后打印类名。
- `wakeup_proc()`：lab5 只把 `state` 置 `PROC_RUNNABLE` 并清 `wait_state`；lab6 在进程不是 `current` 时调用 `sched_class_enqueue(proc)`，把入队交给当前调度类。
- `schedule()`：lab5 遍历 `proc_list` 找下一个 RUNNABLE；lab6 改为“清 `need_resched` → 当前仍 RUNNABLE 则 `enqueue(current)` → `pick_next()` → 非空则 `dequeue(next)` → 空则 `idleproc` → `proc_run(next)`”。
- 解耦：这三个函数只认 `sched_class` 的接口和全局 `rq`，代码里不出现链表/斜堆、时间片/stride 等算法细节。

**问题4：调度类初始化流程**

- 启动流程（`kern/init/init.c`）：`cons_init()` → `dtb_init()` → `pmm_init()` → `pic_init()` → `idt_init()` → `vmm_init()` → `sched_init()` → `proc_init()` → `clock_init()` → `intr_enable()` → `cpu_idle()`。
- `sched_init()` 内部：初始化 `timer_list` → 选定 `sched_class` → `rq = &__rq`、`max_time_slice = MAX_TIME_SLICE` → `sched_class->init(rq)` 建立空队列 → 打印 `sched class: stride_scheduler`。
- `default_sched_class` 的关联：它是 `default_sched.c` 中定义的全局 `struct sched_class` 实例，五个成员分别指向 RR 的实现函数；`default_sched.h` 用 `extern` 暴露，`sched.c` 通过 `sched_class` 指针调用，`sched_init()` 里一句赋值就完成关联；`stride_sched_class` 同理。
- 之后：`proc_init()` 用 `alloc_proc()` 创建 idleproc/initproc（调度字段初始化为空），`wakeup_proc()` 把 initproc 入队，`cpu_idle()` 里的 `schedule()` 第一次真正选择进程。

**问题5：进程调度流程与 `need_resched` 的作用**

- 流程：

![进程调度流程](images/sched-flow.png)

- `need_resched` 的作用：

a. 统一“请求调度”的信号：时钟中断只置位、不切换，避免在中断上下文里直接 `schedule()`。

b. 决定切换点：只有 `trap()` 返回用户态前，以及显式调用 `schedule()` 的地方才真正切换。

c. 防止重复调度：`schedule()` 开头清零，处理完本次请求后不会反复触发。

d. 主动让出也走同一路径：`do_yield()` 置位；`do_wait()`/`do_exit()` 改状态后调用 `schedule()`。

**问题6：调度算法切换机制**

- 以 Stride 为例，需要改三处：

a. 实现：`default_sched_stride.c` 写五个接口（外加 `proc_stride_comp_f`），定义 `struct sched_class stride_sched_class = {...}`。

b. 声明：`default_sched.h` 中 `extern struct sched_class stride_sched_class;`。

c. 切换：`sched_init()` 中把 `sched_class = &default_sched_class;` 改为 `&stride_sched_class;`。

- 若算法需要额外状态，还要在 `proc_struct`/`run_queue` 中预留字段并在 `alloc_proc()` 初始化（lab6 已为 Stride 预留 `lab6_run_pool`、`lab6_stride`、`lab6_priority`）。
- 不需要改：`schedule()`、`wakeup_proc()`、`sched_class_proc_tick()`、`trap.c`、系统调用。
- 为什么便于切换：接口统一为五个函数，切换点只有一个指针；算法状态放在 `proc_struct` 中，数据结构由算法自己管理；两个类可以同时编译进内核，改一行即可更换，必要时还能在运行时切换。

***

### 模块二理解练习：理解Round Robin调度算法的实现

**负责人：** 2411617-陈彦冰

题目如下

```markdown
· 比较一个在lab5和lab6中均存在但实现不同的函数，说明为什么需要这一改动，以及不修改可能产生的问题。可以参考kern/schedule/sched.c，也可以选择其他函数。
· 描述你的提示词让 AI 生成的 RR 调度模块如何实现各项调度接口，解释关键链表操作和边界情况的处理方式。
· 分析 Round Robin 调度算法的优缺点，并讨论时间片大小对系统性能的影响。
· 拓展思考：如果要让 AI 生成支持优先级的 RR 调度器，你会如何修改提示词？当前生成的实现是否支持多核调度？如果不支持，提示词还需要增加哪些要求？
```

回答：

问题1：比较 lab5 和 lab6 的 `schedule()`

- **lab5 的实现**（lab5/code/kern/schedule/sched.c）：

清除 `current->need_resched`，然后直接遍历 `proc_list`，找下一个 `PROC_RUNNABLE` 且不是 `idleproc` 的进程；找不到就回退 `idleproc`；最后 `proc_run(next)`。它只按进程链表顺序轮转，不涉及运行队列、时间片或优先级。

- **lab6 的实现**（lab6/code/kern/schedule/sched.c）：

清除 `need_resched` 后，如果 `current` 仍是 `PROC_RUNNABLE`，先 `sched_class_enqueue(current)` 把它放回当前调度类的运行队列；然后 `next = sched_class_pick_next()` 选下一个，非空则 `sched_class_dequeue(next)` 摘除；空队列回退 `idleproc`；最后 `proc_run(next)`。

- **为什么必须改**：lab6 引入了 `sched_class` 和 `run_queue`，RR/Stride 的策略、时间片、优先级都记录在调度类自己的运行队列里。`schedule()` 必须通过调度类接口选进程，RR/Stride 才能真正生效；否则调度类只是一个“被调用但没参与决策”的摆设。
- **不修改会产生的问题**：
    - `sched_class_pick_next`/`dequeue` 永远不会被调度主流程调用，RR/Stride 的运行队列只进不出；实际选进程仍然按 `proc_list` 顺序，时间片和优先级都不起作用。
    - lab6 的 `wakeup_proc()` 会把被唤醒进程 `sched_class_enqueue()` 进运行队列；如果 `schedule()` 不负责出队，进程运行后仍留在队列里，下次睡眠再被唤醒就会重复入队，触发 `assert(list_empty(&proc->run_link))` 或破坏链表、使 `proc_num` 虚增。
    - 睡眠/僵尸进程可能滞留在运行队列中；如果后续使用该队列，`pick_next` 可能返回非 RUNNABLE 进程。
    - 单元测试直接调用调度类函数，可能仍然 PASS，从而掩盖“真实调度没有走调度类”的问题。

问题2：RR 模块如何实现各项调度接口

- **`RR_init`**：`list_init(&rq->run_list)` 把 `run_list` 初始化成空的双向循环链表（哨兵自环）；`proc_num = 0`；`max_time_slice = MAX_TIME_SLICE`。这里必须自己设置 `max_time_slice`，因为单元测试会对一个 memset 0 的局部 `run_queue` 直接调用 `init` 并断言该值。
- **`RR_enqueue`**：先 `assert(list_empty(&proc->run_link))` 防止重复入队；再用 `list_add_before(&rq->run_list, &proc->run_link)` 把进程插到哨兵之前，也就是队尾，保证 FIFO；然后绑定 `proc->rq = rq`；时间片非法（`<=0` 或超过上限）时补满 `max_time_slice`，否则保留剩余时间片，避免被抢占/主动让出后丢失配额；最后 `proc_num++`。
- **`RR_dequeue`**：先断言 `!list_empty(&proc->run_link) && proc->rq == rq`，防御空队列、错误队列和重复出队；再用 `list_del_init(&proc->run_link)` 摘链并把节点恢复成自环，保证节点之后还能安全复用；最后 `proc_num--`。`proc->rq` 保持原值，下一次 enqueue 会重新绑定。
- **`RR_pick_next`**：如果 `list_empty(&rq->run_list)` 返回 `NULL`（框架据此回退 `idleproc`）；否则取 `list_next(&rq->run_list)` 作为队首，用 `le2proc(le, run_link)` 把链表节点转回进程控制块。该函数只“窥视”队首，不摘链、不修改任何状态，实际出队由框架随后调用 `RR_dequeue` 完成。
- **`RR_proc_tick`**：每次时钟中断把 `time_slice` 减 1；如果遇到非法负值则钳到 0；当 `time_slice == 0` 时置 `need_resched = 1`，通知 trap 返回路径重新调度。它不在 tick 中把时间片重置为最大值，补满动作发生在下一次 `RR_enqueue`。
- **`default_sched_class`**：把上述五个函数注册到通用调度框架，`name` 严格为 `"RR_scheduler"`；`sched_init()` 把 `sched_class` 指向该实例。
- **关键链表操作**：`list_add_before` 实现尾部入队，`list_next` 取队首，`le2proc` 完成节点到 PCB 的转换，`list_del_init` 安全摘链，`list_empty` 用于空队列判断和重复入队检测。
- **边界情况**：空队列时 `pick_next` 返回 `NULL`；重复入队用断言暴露；非法时间片在 enqueue 时补满；时间片耗尽/负值在 tick 中置 0 并设置 `need_resched`；不按 `proc->state` 过滤（mock 进程 state 为 0 也要能被选中）；不依赖 `current`/`idleproc`/`proc_list` 等全局状态；`run_link`、`proc->rq`、`proc_num` 在入队/出队时保持一致。

问题3：Round Robin 的优缺点与时间片大小的影响

- **优点**
    1. 公平：所有可运行进程按 FIFO 顺序轮流获得 CPU，同优先级下不会饿死；最坏等待时间大致有界（约 `(n-1) × 时间片`）。
    2. 简单、开销低：`enqueue` 尾插、`pick_next` 取队首、`dequeue` 摘链都是 O(1)（链表操作），实现和调试都简单。
    3. 抢占式、响应性较好：适合分时/交互系统，不会让一个长任务长期占住 CPU。
    4. 行为可预测：每个进程获得的时间片大致相等，便于分析。
- **缺点**
    1. 不区分优先级、紧急程度和进程类型：CPU 密集型和 I/O 密集型、交互式和批处理进程一视同仁。
    2. 固定时间片带来“吞吐量 vs 响应时间”的权衡；时间片过小或过大都会有问题。
    3. 不适用于实时系统，也无法体现“高优先级进程应更快得到 CPU”的需求。
    4. 进程数很多时，轮转一圈的等待时间变长；如果时间片很大，会退化成 FCFS，出现短任务等待长任务、 convoy effect 等问题。
- **时间片大小的影响**
    1. 时间片太小：上下文切换、调度器、cache/TLB 失效的开销占比升高，有效吞吐量下降；但响应更及时、公平粒度更细。
    2. 时间片太大：切换次数减少，吞吐量提高；但交互响应变差，短任务要等长任务跑完，RR 逐渐退化成 FCFS。
    3. 选择原则：时间片应远大于一次上下文切换的开销，同时小到能满足交互延迟要求；实际系统常取 10–100ms，或根据负载动态调整。
    4. 当前实现使用固定的 `MAX_TIME_SLICE = 5` 个 tick（本实验 tick 约 10ms，即约 50ms），实现简单，但没有根据进程数/负载自适应。

问题4：支持优先级的 RR 提示词及当前实现是否支持多核

- **如果要让 AI 生成“支持优先级的 RR”，需要在提示词里增加以下内容：**
    1. **优先级语义**：允许读取 `proc->lab6_priority`，明确“数值越大优先级越高”；默认 0 按 1 处理（与 `lab6_set_priority` 一致）。当前提示词禁止访问 `lab6_priority`，这一条要改。
    2. **队列组织**：仍只用 `run_list`，但 `enqueue` 按优先级**降序插入**；同优先级进程保持 FIFO（插到同优先级队尾）。`pick_next` 直接取队首，即最高优先级。这样不需要给 `struct run_queue` 增加字段。
    3. **时间片策略**：明确高优先级是否获得更大/更多时间片；如果按优先级比例分配，要给出计算公式、上限和最小 1 个 tick 的保护。
    4. **抢占与老化**：高优先级进程被唤醒时，是否立即置 `current->need_resched` 抢占当前进程；低优先级进程长期得不到 CPU 时是否做 aging（例如等待超过 N 个时间片提升优先级）。如果不做 aging，要明确“允许饿死”这一取舍。
    5. **边界与验收**：优先级 0/负数怎么处理；同优先级 FIFO；最高优先级优先；队列 `run_link`/`rq`/`proc_num` 一致；用 `priority.c` 或自定义测试验证不同优先级获得的 CPU 时间比例；重复入队/空队列断言。
    6. **范围调整**：如果要实现“唤醒即抢占”，可能需要允许 `enqueue` 访问 `current`，或在框架层设置 `need_resched`；这要明确放宽当前“不得依赖 current”的约束。
- **当前实现是否支持多核调度：不支持。原因如下：**
    1. `sched.c` 只有一个全局 `static struct run_queue __rq`、一个全局 `sched_class` 和一个全局 `rq`；所有 CPU 共用同一个运行队列。
    2. `current`、`idleproc` 都是全局单例；没有 per-CPU 的 current/idle。
    3. `struct proc_struct` 只有一个 `run_link` 和一个 `rq`，一个进程只能挂在一个运行队列上；没有迁移/亲和性设计。
    4. 队列操作依赖 `local_intr_save` 关中断来保证临界区，没有 per-run-queue 自旋锁、原子操作或内存屏障，不能安全支持多核并发。
    5. `sched_class` 里虽然有 `load_balance`/`get_proc` 的注释接口，但没有实现；没有负载均衡、IPI、per-CPU 时钟节拍等机制。
- **如果要在提示词里要求多核支持，至少需要增加：**
    1. per-CPU 运行队列（如 `__rq[NR_CPUS]`）、per-CPU `current`/idle、按 hartid 选择队列；
    2. 每个运行队列一把锁，入队/出队/选择/迁移的锁顺序和临界区规则；原子状态与内存屏障；
    3. 进程亲和性、迁移规则（迁移前先从旧队列摘除，避免重复挂链）；
    4. 负载均衡接口（`load_balance`/`get_proc`）及触发时机（定时/IPI）；
    5. per-CPU 时钟中断、`need_resched` 和 IPI 唤醒/抢占；
    6. 并发压力测试：不丢进程、不重复入队、不破坏 `proc_num`，以及锁竞争/死锁检查；
    7. 放宽当前“只改 `default_sched.c`、不得依赖 `current`/全局变量”的范围，允许修改 `sched.c`/`sched.h`/`proc.h` 等框架代码。

***

### 模块三理解练习：理解Stride Scheduling调度算法的实现

**负责人：** 2414113-焦程远

题目如下

```markdown
· 说明提示词如何描述 Stride 调度规则、运行队列数据结构、stride溢出处理和调度框架接口，并分析 AI 生成结果是否满足这些要求。
· 简要证明或说明（不必特别严谨，但应当能够“说服你自己”），为什么 Stride 算法中，经过足够多的时间片之后，每个进程分配到的时间片数目和优先级成正比。
```

回答：

问题1：提示词对 Stride 调度实现的要求，以及生成结果分析

- **调度规则**：提示词明确要求每次选择 `lab6_stride` 最小的进程；进程被选中时累加 `pass = BIG_STRIDE / priority`，其中 `BIG_STRIDE = 0x7FFFFFFF`。由于 `alloc_proc()` 初始优先级可能为 0，必须将 0 按 1 处理，避免除零。
- **运行队列数据结构**：要求使用斜堆作为优先队列，`rq->lab6_run_pool` 保存堆根，进程的 `lab6_run_pool` 作为堆节点；借助 `skew_heap_insert()`、`skew_heap_remove()` 和 `le2proc()` 完成入队、出队和节点到进程的转换。堆顶就是 stride 最小的进程；空堆时 `pick_next` 返回 `NULL`。
- **溢出处理**：提示词要求 stride 使用 32 位无符号值，并通过差值转有符号数比较，不能直接比较两个 `uint32_t`。实现中 `proc_stride_comp_f()` 计算 `int32_t c = p->lab6_stride - q->lab6_stride`，再返回 -1、0 或 1。配合 `BIG_STRIDE` 和 stride 差值有界的前提，可在无符号计数回绕后仍正确比较。
- **调度框架接口**：要求实现 `init/enqueue/dequeue/pick_next/proc_tick` 五个接口并注册为 `stride_sched_class`，类名为 `"stride_scheduler"`。`pick_next` 只更新 stride 并返回进程，真正摘除由框架随后调用 `dequeue` 完成；`proc_tick` 扣减时间片、耗尽时置 `need_resched`，不直接切换进程。提示词还要求在 `sched_init()` 中选择该类，以保证实际运行使用 Stride。
- **边界条件与验收**：提示词覆盖初始化（包括设置 `max_time_slice`）、重复入队/出队、非法时间片、优先级为 0、空队列、节点复用和 stride 溢出，并要求编译、`make grade` 及 `priority` 程序验证。
- **生成结果是否满足要求**：满足。`stride_init()` 初始化链表、斜堆根、进程数和最大时间片；`stride_enqueue()` 检查节点孤立、修正非法时间片并入堆；`stride_dequeue()` 删除节点后调用 `skew_heap_init()` 重置节点，保证进程再次入队可用；`stride_pick_next()` 取堆顶并按优先级增加 stride；`stride_proc_tick()` 负责扣片和请求重调度；比较函数以有符号差值处理回绕。调度类实例也注册了五个接口，报告中的测试结果显示 RR/Stride 测试通过、`priority` 程序正常结束并取得 60/60。实现使用 `int32_t` 差值后显式返回 -1/0/1，与提示词要求的差值比较语义一致。

问题2：为什么长期获得的时间片数与优先级成正比

设进程 i 的优先级为 p_i（p_i > 0）。每次获得调度后，它的 stride 增加量为：

`pass_i = BIG_STRIDE / p_i`

优先级越高，单次增加量越小，因此它的 stride 会相对较慢地增长，也就更容易在后续调度中再次成为 stride 最小的进程。

假设一组进程在观察期间始终处于可运行状态，且每次被选中都获得相同长度的时间片。经过足够多次调度后，调度器反复选择 stride 最小者，各进程的 stride 会大致保持在相近范围内。若进程 i 已获得 n_i 个时间片，则忽略初始 stride 和有限的波动，有：

`stride_i ≈ n_i * BIG_STRIDE / p_i`

因为各进程的 stride 大致相近，`n_i * BIG_STRIDE / p_i` 也大致相等；约去所有进程共有的 `BIG_STRIDE`，得到：

`n_i ∝ p_i`

例如，优先级为 4 的进程长期获得的时间片数大约是优先级为 2 的进程的两倍。这里的结论针对持续可运行且时间片长度相同的进程；进程阻塞、初始 stride 差异和有限运行时间会造成短期偏差，但不会改变该算法的长期分配趋势。

***

## 五、测试与验证

**测试截图：**

以下为make qemu测试结果：

![lab6测试结果](images/test_result.png)

以下为make grade打分结果：

![lab6打分结果](images/total_score.png)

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

***

## 六、实验总结与收获

### 对操作系统的理解

1. 本实验中的重要知识点，及其与 OS 原理的对应关系和差异：
    - **进程控制块中的调度字段**（`rq`、`run_link`、`time_slice`、`lab6_run_pool`、`lab6_stride`、`lab6_priority`）↔ OS 原理中的 **PCB 与就绪队列**。原理把"就绪"抽象为队列成员，实验则把它落实为 PCB 内的链表节点和斜堆节点，所以同一进程要同时维护两套队列结构，这是原理图中看不到的实现约束。
    - **调度类 `sched_class` 与五个函数指针** ↔ **机制与策略分离、可插拔调度器**。原理侧重各种算法的规则，实验把"何时调用 init/enqueue/pick_next/proc_tick"固定成框架，算法只负责填接口。
    - **时钟中断、时间片与 `need_resched`** ↔ **抢占式调度与时间片轮转**。原理说"时间片用完就切换"，实验中要拆成"中断里扣时间片、置 `need_resched`"和"`trap()` 返回前 `schedule()`"两步，内核态中断并不会立即切换。
    - **RR 与 Stride** ↔ **轮转调度与比例公平**。RR 只保证均分；Stride 用 `pass = BIG_STRIDE / priority` 把分配比例与优先级挂钩，并且要处理 32 位 stride 溢出（用带符号差值比较）和优先级为 0，这比原理中的公式多了工程细节。
    - **`schedule()` 的调用点** ↔ **调度时机（自愿/非自愿切换）**。原理中调度可发生在任意调度点，实验里只发生在显式调用 `schedule()` 的地方，切换点集中且可数。
2. OS 原理中很重要、但本实验没有对应上的知识点：
    - **多核（SMP）调度与负载均衡**：实验是单核单运行队列，`sched_class` 里只留了 `load_balance` 的注释。
    - **实时调度与优先级反转**：EDF、RMS 等保证截止时间的算法，以及优先级继承等机制，实验都没有涉及。
    - **更复杂的公平调度**：CFS 的红黑树与 `vruntime`、多级反馈队列（MLFQ）、组调度与带宽控制。
    - **调度与阻塞/同步的完整交互**：实验只有简单的 `PROC_SLEEPING` 和关中断保护，缺少等待队列、运行队列锁（`rq_lock`）等机制。

### AI 协作开发的经验

- 提示词要写到“可执行”的程度：指明文件、标记注释和旧函数的位置，并明确“原函数不在标记下方就整段删除、在标记下方重写”，否则 AI 容易只输出代码片段或改错位置。
- 把“不能动”的东西列成清单：Lab 5 的初始化字段、其他实验的标记注释——笼统说“保留现有代码”没有约束力，逐项列出才有效。
- 规格比示例重要：用 Pre/Post/Case 写清边界，生成的代码才经得起 `make grade`。
- 必须用运行结果验收：AI 能写出“看起来对”的代码，但还是要以 QEMU 输出和评分脚本为准；发现前后要求冲突时，反过来修正提示词，而不是守着最初的措辞。
- 人负责边界和判断：AI 适合补全实现、整理材料，但哪些能改、验收标准是什么、结论是否成立，仍要自己确认。

***
