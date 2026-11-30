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

## 一、实验环境

| 成员 | AI 编程工具 | 底层模型 | 备注 |
| --- | --- | --- | --- |
| 2413094-卢思齐 | Copilot（VS Code插件） | DeepSeek-V4-pro | 自定义Agent |
| 2411617-陈彦冰 | Claude Code（VS Code插件） | DeepSeek-Flash |  |
| 2414113-焦程远 | Copilot（VS Code插件） | DeepSeek-V4-pro | 自定义Agent |

**说明：**

- **AI 编程工具**：指具体使用的终端工具、编辑器插件、桌面应用或浏览器界面
- **底层模型**：指该工具使用的大语言模型及版本

***

## 二、实验内容与实现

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

***

