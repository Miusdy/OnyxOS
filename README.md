# OnyxOS

> 基于 xv6-riscv 演进的 RISC-V 64 位操作系统，持续扩展自有特性。

OnyxOS 以 **xv6-riscv**（`riscv` 分支，基线 `9e3161a`）的内核骨架为基础，在其上按批次扩展操作系统能力：进程与内存观测、调度、写时复制、信号与终端作业控制、用户身份与文件权限、虚拟内存映射。开发以「每批只增加一个可独立验证的能力」为单位推进，每批改动后执行完整回归。

当前版本：**v1.0.1**（2026-12-21），发布说明见 [CHANGELOG.md](CHANGELOG.md)，项目简介见 [ABOUT.md](ABOUT.md)。阶段一至四已完成，批次 14–27 已交付，阶段五已完成整体验收。[当前进度](#当前进度)列出主线已有能力与后续计划。

- 第一次使用？请阅读[普通用户使用指南](USER_GUIDE.md)，从环境准备、登录到文件操作与备份逐步上手；想先了解项目定位与发行包内容，请看 [ABOUT.md](ABOUT.md)。
- 各能力的实现细节与验收结论见[开发手册](docs/README.md)。
- 开发环境、验证流程与提交要求见 [AGENTS.md](AGENTS.md)。

---

## 文件结构

```
OnyxOS/
├── kernel/             内核源码
├── user/               用户程序与 Shell
├── common/             内核与用户共享的认证代码（PBKDF2 口令哈希）
├── mkfs/               文件系统镜像生成工具
├── docs/               设计文档与阶段验证记录
├── tools/              宿主工具：镜像检查/写入、地址符号化
├── .github/workflows/  Linux / macOS CI
├── Makefile            构建、QEMU 启动、格式化入口
├── AGENTS.md           开发环境、验证与提交要求
├── tests/              宿主工具、Shell、DevLink 与内核回归测试
├── README.md           本文档
├── README              xv6 原始说明，随 fs.img 打包，不是本文档
└── LICENSE / LICENSE.xv6   本项目与 xv6 的许可证
```

### 内核模块（`kernel/`）

| 文件 | 职责 |
| --- | --- |
| `entry.S` / `start.c` / `main.c` | 引导与初始化 |
| `proc.c` / `swtch.S` / `trap.c` | 进程、调度、信号投递与陷阱 |
| `vm.c` / `mmap.c` / `kalloc.c` | 页表、按需分页、映射、物理页分配与引用计数 |
| `fs.c` / `log.c` / `bio.c` / `file.c` / `pipe.c` | 文件系统、日志、块缓存与文件抽象 |
| `exec.c` / `sysfile.c` / `sysproc.c` / `syscall.c` | 程序加载与系统调用 |
| `console.c` / `uart.c` / `printk.c` | 控制台、串口、内核输出与日志环形缓冲区 |
| `virtio_disk.c` / `plic.c` | 磁盘驱动与中断控制器 |
| `spinlock.c` / `sleeplock.c` | 自旋锁与睡眠锁 |
| `syscall.h` / `defs.h` / `vm.h` / `proc.h` | 系统调用编号与函数原型 |
| `psinfo.h` / `fsstat.h` / `sysinfo.h` / `minios.h` / `mman.h` | 内核与用户共享的结构体与常量 |

### 用户程序（`user/`）

- `sh.c`：Shell，内建 `cd`、`jobs`、`fg PGID`、`bg PGID`、`umask [OCTAL]`、`export NAME=value`、`exit`，支持 `$?` 退出状态、`&&`/`||` 短路、单双引号、`$NAME` 展开与 `*`/`?` 通配，支持前台/后台进程组。
- OnyxOS 新增的命令与自检程序：见下方[常用命令](#常用命令)。
- 镜像内置 **60** 个用户程序，完整清单见 `Makefile` 的 `UPROGS`。

---

## 快速开始

### 依赖

| 组件 | 要求 |
| --- | --- |
| RISC-V GCC + binutils | 支持 `rv64gc`；`Makefile` 自动探测常见前缀，也可用 `TOOLPREFIX=` 指定 |
| QEMU | `qemu-system-riscv64` ≥ 7.2 |
| 宿主 C 编译器 | `gcc`（构建 mkfs）、`cc`（认证测试，需支持 `-shared -fPIC`）|
| Python | ≥ 3.11，推荐 3.12；测试仅用标准库 |
| 其他 | GNU make、Perl、bc |
| clang-format | 21.x，与项目格式基准一致 |

macOS 可用 `brew install riscv64-elf-gcc qemu python@3.12`。

### 构建与运行

```sh
make qemu          # 构建内核与 fs.img，并启动 QEMU
make fs-toys.img   # 可选娱乐镜像：在常规程序之外额外包含 toy
make qemu-toys     # 用 fs-toys.img 启动（默认 fs.img 不包含 toy）
make package       # 生成发行包 dist/onyxos-v<版本>.tar.gz（源码 + 预编译镜像 + run.sh）
make clean         # 清理构建产物，会一并删除 fs.img、fs-toys.img 与 dist/
```

QEMU 默认参数为 `-m 128M -smp 3`，可用 `make qemu CPUS=1` 改变 hart 数。

### 登录与账户

启动后先出现 `login:`。镜像预置三个账户，格式为 `用户名/初始口令`：

| 账户 | 口令 | uid | 家目录 |
| --- | --- | --- | --- |
| `root` | `root` | 0 | `/` |
| `alice` | `alice` | 1001 | `/home/alice` |
| `bob` | `bob` | 1002 | `/home/bob` |

输入口令时不回显，认证成功后才进入 Shell。root 可用 `passwd NAME` 修改任一预置账户口令。内核测试以认证后的 root 身份运行。

### 常用命令

在 `$` 提示符下输入 `ls` 等不含 `/` 的外部命令时，Shell 先尝试执行当前目录的同名程序，失败后再试根目录。输入 `./ls` 或 `/ls` 时只尝试指定路径。

| 命令 | 作用 |
| --- | --- |
| `help [command]` | 命令索引；`*` 标出 OnyxOS 新增命令 |
| `ps` | 进程列表，含 `vsz`/`rss` 与用户态/内核态 CPU 时间 |
| `top [n]` | 周期刷新进程表与 CPU 增量，给出 n 时刷新 n 次后退出 |
| `free` | 物理内存总量 / 已用 / 空闲 |
| `df` | 文件系统用量（块 / inode） |
| `neofetch` | 系统概览（在线 hart 数、磁盘 I/O、缓存命中、缺页） |
| `dmesg` | 回放内核日志环形缓冲区（仅 root） |
| `id` / `whoami` | 查看当前身份 |
| `chmod mode path` | 修改权限位，属主或 uid 0 可用 |
| `passwd NAME` | root 修改预置账户口令 |
| `login` | 口令认证入口，由 `init` 启动，直接执行要求 root |
| `mv source dest` | 重命名文件或目录；同目录或跨目录，目标已存在时文件会替换、目录会拒绝 |
| `sleep seconds` | 等待 0 到 86400 个整数秒，0 立即返回。Ctrl-C 可终止前台等待 |
| `true` / `false` | 什么都不做，分别以 0 和 1 退出，给 `&&`、`||` 提供稳定输入 |
| `pwd` | 打印当前目录的绝对路径；没有 `getcwd`，由目录身份逐层还原，失败时返回 1 |
| `cp source dest` | 复制普通文件到尚不存在的名称；目标已存在时拒绝，且不改动它 |
| `umask [OCTAL]` | Shell 内建：显示或设置文件创建掩码；必须单独一行，外部程序改不了父 Shell 的掩码 |
| `cputest` / `waitxtest` | CPU 时间统计与子进程账目回收自检 |
| `priotest` | 调度优先级与老化自检 |
| `kmemtest` | 分配器会计与泄漏自检 |
| `cowtest` | 写时复制 fork 自检 |
| `sigtest` | 信号屏蔽、处理器返回与进程组停止/继续自检 |
| `idtest` / `permtest` / `privtest` | 身份规则、权限判定与特权边界自检 |
| `mmaptest` | 映射、按需加载、COW 与资源回收自检 |
| `mixstress` | fork/wait、管道、COW、文件操作的组合压力测试 |
| `fslimit [n]` | 目录与容量边界自检：跨间接块、上限推导、inode / 块耗尽与名字截断 |
| `trace [-f] [-o file] [-e call,...] command` | 系统调用飞行记录：按 pid/ppid 打印参数、路径与返回值；`-p PID` 附着到已有进程 |
| `tracetest` | 飞行记录器自检：失败调用、ppid、按 pid 附着、关闭、权限过滤、回绕、并发写者与 CLEAR |
| `check [--stats \| --share]` | 内核不变式检查：进程表、VMA、fd、inode/目录、位图、日志头、页分配器与页表物理页引用审计；`--stats` 只打印计数，`--share` 在 fork 出的子进程保持 COW 共享页时扫描 |
| `prof rate US` / `prof run [-i US] cmd` | 采样剖析：默认每 100 ms 采一个 PC，可设 100–100000 us 间隔，输出近似样本数、热点地址，配 `tools/symbolize.py` 还原 |
| `proftest` | 采样剖析自检：用户/内核模式区分、停止后不再变化、清空生效、细粒度间隔不放大 CPU tick |
| `failtest` | 故障注入自检：`kalloc`/`copyout`/`writei`/`dirlink`/`log_commit` 失败后系统恢复、无泄漏且 `check` 零违规 |
| `renametest` | `rename` 自检：同目录/跨目录、覆盖目标、同 inode、拒绝目录 |
| `excltest` | `O_EXCL` 自检：拒绝已存在的名称、不带 `O_CREATE` 时拒绝、描述符耗尽时失败留下的空文件 |

可选娱乐镜像 `fs-toys.img` 额外提供 `toy`（`toy fortune|postcard|maze|aquarium|life|selftest`，ASCII 小游戏与逻辑自检）；默认 `fs.img` 不包含它，`help` 在默认镜像中也不会列出 `toy`。用法与边界见[批次 27 记录](docs/README.md#batches)。

---

## 宿主工具

`tools/` 下的脚本在宿主侧处理镜像和地址；`onyxctl.py` 例外，它通过 `make dev` 提供的本机 socket 驱动客户机。两者都不改系统调用接口或磁盘格式。

```sh
python3 tools/onyxfs.py fsck fs.img              # 校验 superblock、日志、位图、inode、目录项、nlink
python3 tools/onyxfs.py ls fs.img /etc           # 只读浏览
python3 tools/onyxfs.py cat fs.img /etc/passwd   # 按原样输出文件内容
python3 tools/onyxfs.py stat fs.img /README      # inode 字段
python3 tools/onyxfs.py put fs.img note.txt      # 写入一个普通文件到根目录

ADDR=$(riscv64-linux-gnu-nm kernel/kernel | awk '$3 == "panic" {print "0x" $1; exit}')
python3 tools/symbolize.py --kernel "$ADDR"      # panic at ./kernel/printk.c:...
python3 tools/symbolize.py --user ls 0x2e4       # user/ls.c:...
python3 tools/symbolize.py user/_ls:0x2e4        # 同上，直接写 ELF
cat addresses.txt | python3 tools/symbolize.py   # 也可从 stdin 读

make dev                                         # 启动带 DevLink 的客户机
python3 tools/onyxctl.py ping                    # 探活
python3 tools/onyxctl.py exec testrun cowtest    # 在客户机里执行并回收输出
python3 tools/onyxctl.py exec --stream sh /tmp/script.sh  # 边运行边输出合并流
python3 tools/onyxctl.py put user/_echo /tmp/echo 0755
python3 tools/onyxctl.py get /tmp/echo ./echo.back
python3 tools/onyxctl.py stat /etc/passwd
python3 tools/onyxctl.py klog --seq 0
make dev-reload                                  # 另开终端：保存 user/*.c 后自动重建并运行
```

- 所有命令都接受 `--json`，输出字段固定，供脚本和测试使用。
- 布局常量（`BSIZE`、`NDIRECT`、`DIRSIZ`、`FSMAGIC`、`NINODES`、`FSSIZE`、`LOGBLOCKS` 及派生值）每次运行都从 `kernel/fs.h`、`kernel/types.h`、`kernel/param.h`、`mkfs/mkfs.c` 解析；解析失败时报出文件名和缺失的名字，不使用默认值。
- `symbolize.py` 依次用 `--toolprefix`、`TOOLPREFIX`、`riscv64-elf-`、`riscv64-linux-gnu-` 等前缀查找 `addr2line`；都找不到时列出尝试过的名字并退出 2。内核默认 `kernel/kernel`，`NAME:地址` 形式的 `NAME` 按 `user/_NAME` 或路径解析。
- `onyxfs.py` 退出码：0 成功，1 发现问题或拒绝执行，2 用法或头文件解析错误。

DevLink 说明：

- `make dev` 只在 `make qemu` 的基础上追加一个 virtio-serial 设备（槽 1、IRQ 2）和一个宿主 UNIX socket（`DEVSOCKET`，默认 `~/.onyx-dev/dev.sock`）。普通 `make qemu` 不加载设备，`/dev/agent` 的读取直接失败，`agent` 进程随即退出。
- 设备节点由 `init` 在每次启动时创建并 `chmod 0600`；只有 root 能打开。宿主 socket 位于临时路径，属于本机开发接口：**没有认证，不要暴露给不可信用户或转发到网络**。
- 协议为 12 字节帧头（magic/type/flags/length/id）加负载，单帧 4 KiB，单次请求/响应上限 64 KiB，支持分片；`exec` 不经过 shell，引号与管道由调用者自行拆分。
- `exec` 把 stdout/stderr 重定向到客户机 root 私有目录 `/dev/ag-output` 内的临时文件，退出后回传并删除；单路输出最多 32 KiB。
- `exec --stream`（协议类型 7/8）把 stdout/stderr 合并到管道，子进程运行期间按块回传，最终响应给出状态、tick、已发送与丢弃字节数；流式上限 32 KiB，超出部分继续排空并计入 dropped；流式请求不重试，需要分离 stdout/stderr 时仍用普通 `exec`。
- `onyxctl.py` 的每个请求都有超时和请求 id，只读请求允许重试；失败时报告请求 id 与已收字节数，不无限等待。`klog --cursor-file FILE --follow` 按 seq 游标增量拉日志；`put -`/`get -` 走 stdin/stdout；`watch` 可以监视整个目录或单个 `.c` 文件。

`put` 的边界：

- 只支持普通文件，写到根目录，不覆盖同名文件，不支持目录、设备节点和硬链接；
- 单文件上限 `MAXFILE * BSIZE`，文件名上限 `DIRSIZ` 字节，写入后模式固定为 `0644`、属主 `root`；
- 只接受干净镜像（日志无未提交事务）：先在内存中重建并经 `fsck` 复检，再写临时副本、`fsync`，最后 `os.replace` 原子替换。任何一步失败都保留原镜像；
- 运行中的 QEMU 持有旧 inode，替换后它继续写旧镜像，不会写坏新镜像；约定先退出 QEMU 再 `put`。

---

## 能力概览

| 能力 | 接口 / 命令 |
| --- | --- |
| 进程表快照、CPU 时间、RSS、优先级 | `psinfo()` → `ps` / `top` |
| 空闲物理内存 | `freemem()` → `free` |
| 内核日志环形缓冲区 | `klog()` → `dmesg` |
| 在线 hart 数、磁盘 I/O、缓存命中、缺页 | `sysinfo()` → `neofetch` |
| 文件系统用量 | `fsinfo()` → `df` |
| 子进程 CPU 时间回收 | `waitx()` → `waitxtest` |
| 调度优先级与老化 | `setprio()` → `priotest` |
| 分配器会计与泄漏检查 | `kalloc_stats()` → `kmemtest` |
| 写时复制 fork | 页引用计数 + `cowfault()` → `cowtest` |
| 信号与终端作业控制 | `sigaction` / `sigmask` / `signal` / `killpg` / `setpgid` / `waitpg` 等 → `sigtest`、Shell `jobs`/`fg`/`bg` |
| 用户身份与文件权限 | `getuid` / `getgid` / `setuid` / `setgid` / `chmod` / `chown` → `id` / `idtest` / `permtest` / `privtest` |
| 口令认证登录 | `login` / `passwd` / `whoami` |
| 虚拟内存映射 | `mmap()` / `munmap()` → `mmaptest` |
| 目录与容量边界 | `fsinfo()` 会计 + 边界断言 → `fslimit` |
| 系统调用飞行记录与 panic 现场 | `tracectl()` / `traceread()` → `trace` / `tracetest` |
| 内核不变式检查（诊断快照，含页表引用审计） | `kcheck()` → `check` / `check --share` |
| 采样剖析（默认 1 tick = 100 ms，可调至 100 us） | `profctl()` / `profdump()` → `prof` / `proftest` |
| 宿主镜像工具与符号化 | `tools/onyxfs.py`（`ls`/`cat`/`stat`/`fsck`/`put`）、`tools/symbolize.py` → `tests/test-tools.py` |
| 排他创建与文件复制 | `open(O_CREATE \| O_EXCL)` → `cp` |
| 进程级创建掩码 | `umask()` → Shell 内建 `umask` |

### Shell 重定向与错误处理

`>` 创建或截断目标文件，`>>` 创建或追加，`<` 从文件读取。追加由 `open` 的 `O_APPEND` 标志实现：每个写入事务在 inode 锁内选择文件末尾，独立打开的并发写入不会互相覆盖。跨多个日志事务的大写入允许按事务块交错，不保证整个大写入不可分割。

语法错误只报告错误并返回提示符，保留当前登录身份、工作目录和作业表；每行解析分配在失败或 fork 后回收。前台命令及管道可通过 Ctrl-Z 停止，再使用 `jobs`、`bg PGID`、`fg PGID` 管理；默认停止/继续保留阻塞管道 I/O，其他可投递信号可使阻塞读返回 -1 或部分写返回已传输字节数。

`$?` 保留最近一次已退出的前台命令状态（包括用 `fg` 恢复的命令）；例如真实退出状态 `-1` 会原样保留，默认 Ctrl-C 终止状态为 `130`。仅暂停作业或在后台运行命令不会更新此值。

### 命令退出状态

用户态命令遵循同一套约定：成功返回 `0`，操作或 I/O 失败返回 `1`，用法错误返回 `2`；诊断写标准错误，正常数据写标准输出。`mkdir`、`rm` 遇到第一个失败就停止，已经完成的部分不回滚；`ls` 会处理完所有路径，只要有一处打开、stat 或读取失败就以 `1` 结束。`echo` 与 `cat` 通过用户库 `writeall()` 写出，输出失败时返回 `1`。新增的 `true`、`false` 分别返回 `0` 和 `1`。

这套约定目前只覆盖 `mkdir`、`rm`、`ls`、`echo`、`cat`、`true`、`false`、`pwd`、`cp`；`ls` 的输出错误仍不参与退出状态，因为它的列表输出还在用 `printf`。

### 脚本与启动脚本

`sh file` 从文件读取命令并执行：脚本模式不打印提示符，跳过以 `#` 开头的行（包括 `#!` 首行和注释），读到文件末尾时以最后一条命令的退出状态退出。在控制台直接输入时，`#` 仍按普通字符处理。

`exec` 识别 `#!`。首行以 `#!` 开头的普通文件按脚本处理，内核改为执行该行给出的解释器，argv 依次是解释器、该行上的可选单个参数、脚本路径，以及调用者除 `argv[0]` 以外的参数。解释器必须是绝对路径；只解析一层，解释器本身是脚本时 `exec` 失败；首行超过 128 字节或可选参数超过 64 字节同样拒绝。脚本自身必须对调用者可执行，否则不会运行。

`init` 在启动 `login` 之前执行一次 `/etc/rc`，由 `sh` 解释，文件不存在时跳过；任何失败只打印一行，不阻塞登录。`mkfs` 生成的 `/etc/rc` 属主为 root、模式 `0755`，默认内容是创建 `/tmp`。

### 引号、变量与通配符

单引号与双引号把空格和 Shell 符号留在同一个参数里，并在展开时去掉引号：双引号内仍展开 `$?` 与 `$NAME`，单引号内什么都不展开。未闭合的引号是语法错误。

`export NAME=value` 设置一个 Shell 变量，`export` 列出全部变量，`$NAME` 在参数里展开，未定义的变量展开为空。`exec` 没有环境块，所以变量只存在于当前 Shell，子进程看不到。

参数里未加引号的 `*` 与 `?` 按目录展开，匹配结果按名字排序；没有匹配时保留原样，加引号的模式不展开。通配只作用于路径的最后一段，目录前缀按字面使用；不支持字符类与反斜杠转义。

### 新增系统调用

编号定义在 `kernel/syscall.h`，分发表在 `kernel/syscall.c`，实现在 `kernel/sysproc.c`、`kernel/sysfile.c` 和 `kernel/mmap.c`，用户桩由 `user/usys.pl` 生成。

| 编号 | 名称 | 用户态原型 |
| --- | --- | --- |
| 23 | `SYS_psinfo` | `int psinfo(struct psinfo *buf, int max)` |
| 24 | `SYS_freemem` | `uint64 freemem(void)` |
| 25 | `SYS_klog` | `int klog(char *buf, int max, uint64 *seq, uint64 *lost)` |
| 26 | `SYS_waitx` | `int waitx(int *status, uint64 *utime, uint64 *ktime)` |
| 27 | `SYS_fsinfo` | `int fsinfo(struct fsstat *st)` |
| 28 | `SYS_sysinfo` | `int sysinfo(struct sysinfo *info)` |
| 29 | `SYS_setprio` | `int setprio(int pid, int prio)` |
| 30 | `SYS_sigaction` | `int sigaction(int sig, void (*handler)(int))` |
| 31 | `SYS_sigmask` | `int sigmask(int mask)` |
| 32 | `SYS_sigreturn` | `int sigreturn(void)` |
| 33 | `SYS_signal` | `int signal(int pid, int sig)` |
| 34 | `SYS_killpg` | `int killpg(int pgid, int sig)` |
| 35 | `SYS_setpgid` | `int setpgid(int pid, int pgid)` |
| 36 | `SYS_getpgid` | `int getpgid(void)` |
| 37 | `SYS_tcsetpgrp` | `int tcsetpgrp(int pgid)` |
| 38 | `SYS_waitpg` | `int waitpg(int pgid, int *status)` |
| 39 | `SYS_jobstate` | `int jobstate(int pgid)` |
| 40 | `SYS_getuid` | `int getuid(void)` |
| 41 | `SYS_getgid` | `int getgid(void)` |
| 42 | `SYS_setuid` | `int setuid(int uid)` |
| 43 | `SYS_setgid` | `int setgid(int gid)` |
| 44 | `SYS_chmod` | `int chmod(const char *path, int mode)` |
| 45 | `SYS_chown` | `int chown(const char *path, int uid, int gid)` |
| 46 | `SYS_ttyecho` | `int ttyecho(int enabled)` |
| 47 | `SYS_mmap` | `void *mmap(void *addr, uint64 len, int prot, int flags, int fd, uint64 off)` |
| 48 | `SYS_munmap` | `int munmap(void *addr, uint64 len)` |
| 49 | `SYS_tracectl` | `int tracectl(int op, int pid)` |
| 50 | `SYS_traceread` | `int traceread(struct trace_entry *buf, int max, uint64 *lost)` |
| 51 | `SYS_kcheck` | `int kcheck(char *buf, int max)` |
| 52 | `SYS_profctl` | `int profctl(int op, int pid)` |
| 53 | `SYS_profdump` | `int profdump(struct prof_rec *buf, int max)` |
| 54 | `SYS_rename` | `int rename(const char *oldpath, const char *newpath)` |
| 55 | `SYS_failctl` | `int failctl(const char *name, int skip, int times, int flags)` |
| 56 | `SYS_umask` | `int umask(int mask)` |

### 虚拟内存映射用法

```c
char *p = mmap(0, 8192, PROT_READ | PROT_WRITE,
               MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
if (p != MAP_FAILED) {
  p[4096] = 'A';   /* 首次访问才分配零页 */
  munmap(p, 8192);
}
```

文件映射使用 `MAP_PRIVATE`、可读普通文件 fd 与页对齐偏移，首次访问按页读取，私有写入不回写文件。完整语义与限制见[阶段四验证记录](docs/README.md#stage4-validation)。

---

## 当前进度

| 范围 | 状态 | 主线交付或剩余工作 |
| --- | --- | --- |
| 阶段一至四 | 已完成 | 包括进程与内存观测、信号与终端作业控制、身份权限与登录、私有虚拟内存映射。 |
| 批次 13 | 已完成 | `fslimit` 已纳入单核和三核回归，覆盖目录边界与资源耗尽场景。 |
| 批次 14–17 | 已完成 | 依次交付宿主镜像工具与地址符号化、系统调用追踪 `trace`、内核不变式检查 `check`、宿主与客户机控制通道 DevLink。 |
| 批次 18、19 | 已完成 | 批次 18 交付采样剖析 `prof` 与 panic 回溯，批次 19 交付故障注入 `failctl` 与 `failtest`。 |
| 批次 20 | 已完成 | 20.1 `rename`/`mv`，20.2 `sleep` 与命令查找，20.3 `$?`、`&&`/`||`、shebang 与 `/etc/rc` 均已交付。 |
| 批次 21–24 | 已完成 | 依次交付命令退出状态与输出错误、用户态 `pwd`、`O_EXCL` 与最小 `cp`、`umask`。 |
| 批次 25 | 已完成 | 目录重命名与崩溃恢复用例、Shell 的引号、`$VAR`/`export` 与通配符。 |
| 批次 26 | 已完成 | `check` 页表物理页引用审计、DevLink 流式 `exec`、`prof` 细粒度采样、`writei`/`dirlink`/`log_commit` 故障注入。 |
| 批次 27（可选） | 已完成 | 可选娱乐镜像 `fs-toys.img` 与 `toy`：`fortune`、`postcard`、`maze`、`aquarium`、`life` 与 `selftest`；默认镜像与回归集合不变。 |

批次 14–20 全部交付后，阶段五已完成整体验收，记录见[阶段五验收](docs/README.md#stage5-validation)。批次 21–27 的实现与验收条件见[批次实施记录](docs/README.md#batches)和[未完成部分实施计划](docs/next-plan.md)；剩余条目为需单独立项的方向级工作。

## 后续规划

除上述批次外，以下是[路线图](docs/README.md#minios-roadmap)中的候选方向。

| 方向 | 计划范围 | 前置条件与验收重点 |
| --- | --- | --- |
| 文件系统 | 在已验证的目录与容量边界基础上探索 VFS / 挂载，再考虑 `/proc` 等伪文件系统 | 先确定磁盘格式与接口边界；验证大文件、磁盘满、挂载路径与崩溃恢复，不能只调大 `FSSIZE` |
| 网络 | QEMU 网卡驱动 → ARP / IPv4 / ICMP → UDP / socket → TCP | 验证收发、边界检查、超时、丢包与资源回收；TCP 作为独立大批次 |
| 用户线程 | 共享地址空间线程 → 线程退出与等待 → 用户同步原语 | 先复核 COW 与页表代码的单线程假设、并发解除映射与多核 TLB 同步，用压力测试验证 |
| 内存压力 | 内存不足错误路径 → 页面回收 → 可选 swap | 需先具备回收策略、页面状态与可控压力测试 |
| 虚拟内存 | 在现有私有映射之上扩展：共享映射、写回、`mprotect`、可执行映射 | 需先明确与 COW、fork 及现有区域管理的交互，并给出失败回滚语义 |

推进方式：每批先写清接口、并发不变式与错误语义，再实现功能与测试；改动共享结构体、系统调用或磁盘格式时同步更新用户程序、镜像生成工具与兼容性说明；每批完成后执行适用的专用测试、完整 `usertests` 与崩溃恢复测试。

---

## 测试

需要 Python 3、QEMU ≥ 7.2、RISC-V GCC/binutils、GNU make 与 bc。

```sh
make test       # 顺序运行公共测试、Linux CI 对应的单核和三核客户机套件
make test-toys  # 可选娱乐镜像回归，默认 CPUS=3；可加 CPUS=1
```

只需复测部分功能时，从仓库根目录运行 `make test-common`（宿主检查和单核镜像冒烟）、`make test-guest CPUS=3`（指定核数的客户机回归），或直接运行单项，例如 `python3 tests/test-shell.py --cpus 1`。完整运行 `make test` 已覆盖这些项目；`make test-toys` 单独使用 `fs-toys.img`，不并入默认 `make test`。

- `dedicated` 集合：`cowtest`、`kmemtest`、`waitxtest`、`cputest`、`priotest`、`idtest`、`permtest`、`privtest`、`mmaptest`、`mixstress`、`sigtest`、`fslimit`、`tracetest`、`check`、`proftest`、`renametest`、`failtest`。
- `test-xv6.py --check` 在每个专用用例成功后，于同一 QEMU 会话末尾执行 `testrun check --stats`，默认关闭。
- 所有 QEMU 测试先认证为 root；每次运行都会重新生成 `fs.img`。
- 每个专用测试默认超时 120 秒，完整 `usertests` 为 600 秒，可用 `--timeout` 调整。
- `--repeat` 只做重复验证，失败不自动重试。
- 日志与 JSON 汇总写入 `test-results/`，最近一次串口输出保留在 `test-xv6.out`。
- `test-tools.py --qemu` 会临时替换 `fs.img` 并在结束后恢复；它同样不能与其他 QEMU 测试并发。
- `test-devlink.py` 自带 `make dev`，使用临时 socket 和独立进程组，结束时杀掉整组并检查没有遗留 QEMU；串口输出写入 `test-results/`。
- `test-toys.py` 每次重建 `fs-toys.img` 并用 `tools/onyxfs.py put` 写入输入夹具，再以 root 与 alice 驱动 `make qemu-toys`；同样不能与其他 QEMU 测试并发。
- 同一 checkout 的 QEMU 测试不能并发执行。
- CI 在 Linux 上以单核/三核各跑一遍完整测试与 `make test-toys`（上限 60 分钟），macOS 验证默认与娱乐镜像的构建。

设计与验收记录：[阶段一](docs/README.md#stage1-validation)、[阶段三](docs/README.md#stage3-validation)、[阶段四](docs/README.md#stage4-validation)、[目录与容量边界](docs/README.md#batch13-plan)、[批次实施记录](docs/README.md#batches)、[项目完整性审计](docs/README.md#integrity-audit)、[路线图](docs/README.md#minios-roadmap)。

---

## 已知限制

- **默认资源配置偏小**：最多 64 个进程、每进程 16 个文件描述符、`FSSIZE = 3600`（3.52 MiB，数据区 3553 块）。日志与缓冲缓存由 `MAXOPBLOCKS` 决定、与磁盘大小无关，位图仍是一块，镜像也不加载进内存，所以调整 `FSSIZE` 只改变镜像体积；`NINODES` 仍是 200，扩容仍需同时评估这几项，不能只改常量。
- **目录项上限是推导值，不是实测值**：一个目录最多 272,384 字节 = **17,024 项**（每项 16 字节；单文件上限 `MAXFILE = 266` 块）。第 **641** 项起走间接块，前 640 项在直接块里。没有穷举测到上限：`dirlink()` 每建一项都要完整扫描目录两遍（判重名、找空槽），建 n 项是 **O(n²)**，17,024 项在 QEMU 里是小时量级。`fslimit` 用算术断言这个数，并实测创建速率供对照。
- **超过 `DIRSIZ` 的名字被截断，不是被拒绝**：14 字符以上的名字只保留前 14 字节且不写 NUL，所以两个只在第 15 个字符上不同的名字是**同一个目录项**（用其中一个新建会打开另一个）。只有整条路径超过 `MAXPATH`（128 字节，含结尾 NUL）时才直接拒绝。
- **三类资源耗尽无法区分**：inode 耗尽、数据块耗尽、目录达到自身上限，用户态一律只看到 `-1`（没有 errno）。但三种失败都是干净的：不会留下半个目录项，已经分配的 inode 会被回收，腾出空间后可以立刻重建。
- **权限模型是最小集**：没有 setuid/setgid 位、sticky 位、补充组、ACL 与文件时间戳。
- **降权不可逆**：只有实际 uid 一个字段，没有 saved-uid，`setuid()` 到非 0 后无法回到 root。
- **uid 0 绕过读写位，但不绕过执行位**：root 能读写任何文件；x 位全清的文件（含目录）对所有人不可执行、不可进入。
- **账户范围固定**：root/alice/bob 由 mkfs 预置，不提供账户增删与普通用户自助改密。
- **观测权限**：`psinfo()` 的身份与统计对所有用户可见；内核日志 `dmesg` 仅 root 可读。
- **信号接口是子集实现**：用户处理器需显式调用 `sigreturn()`，每进程只保存一层处理器上下文，处理期间屏蔽其他可屏蔽信号。
- **Shell 作业表最多 16 项**：`fg`/`bg` 要求显式 PGID；没有 POSIX 会话与 SIGTTIN 规则。
- **mmap 限制**：每进程 16 个区域、单次最多 64 MiB、地址区间 1–2 GiB，不支持共享映射、写回、固定地址、`mprotect` 与可执行映射。
- **宿主工具不改内核，也不重放日志**：`onyxfs.py put` 只写根目录、只加普通文件、不覆盖同名文件，且要求镜像干净；脏镜像先启动客户机恢复日志再写。同一目录下并发执行的 `put` 会依次读取和更新镜像。`fsck` 能定位到 inode/块/目录项，但不修复；有错误时需要用 `mkfs` 重建或对照备份恢复。
- **`fsck` 按“干净镜像”判据检查**：日志有未提交事务、块被标记但无人引用、inode 不可达、`nlink` 与目录项对不上都算错误（退出码 1）。`mkfs` 生成、正常关机后的镜像不会触发这些条件。
- **CPU 时间与内存是采样值**：单次连续占用不足 1 tick（100 ms）的进程可能显示为 0；`uptime()`（仅 hart 0 递增）与被统计进程之间存在核间偏斜，自检容差为 4 tick。
- **`pages_total` 含内核映像页**：不等于 `kalloc` 管理的页数，一致性检查必须用增量。
- **页引用计数只有 1 字节**：上限 255，与 `NPROC = 64` 耦合；提高 `NPROC` 需同时换宽度。计数表占 32 KiB 静态内存，不能关闭。
- **`psinfo()` 成本随进程规模增长**：快照期间对每个进程持 `p->lock` 遍历页表，映射页多的进程会让 `top` 变慢。
- **调度器每 tick 做一次 O(NPROC) 全表扫描**：优先级不继承，子进程从默认优先级开始，需显式 `setprio`。
- **日志是诊断输出，不是可靠通道**：环形缓冲区在拷贝期间回绕时，输出尾部可能是新旧文本的混合。
- **`check` 是诊断快照，不是原子快照**：只在 root、同一时刻只允许一个扫描，结果在系统空闲时最可靠；并发修改可能造成单条假阳性。它只报告不修复，最多记录 16 条违规，其余只计数。
- **页表引用审计的边界**：`check` 逐页把页表引用（用户叶子映射、内核非直接映射叶子、非叶子页表页、根表）与 `page_ref` 对照；共享页（引用计数 > 1）要求页表引用数完全相等，内核映像页要求计数为 1 且无页表引用。`pipe` 缓冲、virtio 队列、`sys_exec`/`psinfo` 临时缓冲等内核私有分配无法按页枚举，只按“引用计数为 1 且无页表引用”放行，因此不能区分同形态的引用泄漏；遍历运行中进程的页表仍可能与缺页或退出并发，报告为 best-effort。
- **采样间隔只在 QEMU virt 的 10 MHz timebase 下换算**：`PROF_RATE` 以微秒计（100–100000，0 恢复 100 ms），内核把早于 tick 的定时器中断当作仅采样中断，不推进 `ticks`、不计入 `u_ticks`/`k_ticks`、不触发调度；换算未在真实硬件验证。报告只给 PC 近似样本数与哈希合并后的计数，样本少于 10 时提示不足以判断。
- **故障注入的边界**：`failctl` 支持 `kalloc`、`copyout`、`writei`、`dirlink`、`log_commit`；`writei` 注入对把目录项写入当作不可失败的调用方会导致内核 panic（`unlink` 的 `unlink: writei`，`rename` 替换目标与跨目录改名时的 `rename: writei target/source/dotdot`）。`log_commit` 注入让本次 `commit()` 在写入任何日志块或家块之前返回失败：事务保留在日志中（缓冲仍被 pin 住），磁盘保持旧的完整状态；下一次文件系统操作、需要日志空间的 `begin_op()` 或 `sync()` 会重试提交，重试前崩溃会整笔丢失该事务并回到旧状态。`end_op()` 返回 `void`，调用方看不到这次失败，这与 xv6 只在 `sync()` 之后承诺持久化一致。
- **`check` 的位图自洽不是“开机后可独立验证”的**：`fs_nused_blocks` / `fs_nused_inodes` 在启动时按位图和 inode 表重新校准，所以两者在运行中天然一致；真正能查出的是**元数据块被标成空闲**这类布局违规。位图与 inode 引用之间的泄漏仍由宿主 `onyxfs.py fsck` 检查。
- **DevLink 是开发接口**：`make dev` 才有的 virtio-serial 通道 + root 客户机进程，没有认证、没有网络监听；`/dev/agent` 为 0600，`onyxctl` 依赖本机 socket 权限。内核不提供内存读写，所有文件操作仍走既有权限检查。
- **DevLink 一次只服务一个宿主连接、一个请求**：agent 串行处理请求，普通 `exec` 输出上限 32 KiB，单次传输上限 64 KiB；流式 `exec` 合并 stdout/stderr，上限同为 32 KiB，超出部分排空后计入 `dropped`，流式请求失败不重试。
- **Shell 变量的范围**：`exec` 没有环境块，变量只存在于设置它的 Shell，子进程与脚本都看不到；`export` 的值按整行取，展开其中的引号与 `$NAME`，不做通配。最多 16 个变量，名字 31 字节、值 95 字节。
- **通配符的边界**：只对路径最后一段做匹配，没有字符类、没有反斜杠转义，也不递归子目录；展开后的参数总数不能超过 `MAXARG`，超出时报 `sh: too many arguments`。
- **目录重命名的边界**：目录可以跨目录移动并更新 `..`，但不能移进自己内部，也不能占用已存在的名称（文件或目录都会被拒绝）；目标已存在时只对普通文件做替换。
- **脚本只解析一层 `#!`**：解释器必须是绝对路径，首行只能带一个可选参数，首行上限 128 字节、参数上限 64 字节；解释器本身是脚本时 `exec` 失败。脚本必须对调用者可执行。`sh` 的脚本模式不向脚本传递参数，也没有变量、引号和通配符。
- **`/etc/rc` 每次启动只执行一次**：由 `init` 用 `sh` 解释，因此不依赖 `#!`；失败只打印一行，不阻塞登录，也不会在每次重新登录时重跑。
- **退出状态约定只覆盖部分命令**：`mkdir`、`rm`、`ls`、`echo`、`cat`、`true`、`false`、`pwd`、`cp` 遵循 0/1/2 约定，其余命令（如 `chmod`、`mv`、`wc`、`grep`）仍沿用各自的旧状态。`ls` 的输出失败不参与退出状态。
- **`umask` 的边界**：只作用于新建 inode 的模式初始化（新文件 `0644 & ~mask`、新目录 `0755 & ~mask`），打开已有文件、`chmod` 与 `mkfs` 预置文件不受影响；设备节点保持原有模式；root 也受自己掩码约束；默认登录策略仍是 0。掩码为 `0777` 时，inode 会被创建，随后 `open` 因权限检查失败，留下一个没有任何权限位的文件。Shell 内建 `umask` 必须单独占一行。
- **`O_EXCL` 与 `cp` 的边界**：`O_EXCL` 只在与 `O_CREATE` 组合时有效，单独使用返回 `-1`；判定在父目录锁内完成，已存在的普通文件、目录、设备或硬链接（包括 14 字节截断形成的别名）都被拒绝，且不会被打开、截断或追加。排他创建不保证整个 `open` 失败无副作用：inode 建好之后若因 fd 或 file 表耗尽而失败，会留下一个空文件。`cp` 只复制普通文件，不覆盖、不递归、不推断目录目标、不保留权限与时间戳；失败时目标可能保留部分内容，它不会替调用者删除这个名称。
- **`toy` 只在可选娱乐镜像中**：默认 `fs.img` 与 `make qemu` 不包含 `toy`，`help` 仅在 `/toy` 存在时列出它。`toy` 以 `-g0` 编译以控制镜像增量：`fs-toys.img` 的 `mkfs` 分配比 `fs.img` 多 64 块（64 KiB，含 `_toy` 的 63 块与目录/inode 开销），静态缓冲约 20 KiB，单帧最大约 1.2 KiB（水族箱）。五个玩法均为 ASCII 输出，随机数只用 xorshift32（仅娱乐，不是密码学随机）。`postcard` 最多 8 行 × 38 列（共 304 列），读满 4096 字节即停止，达到上限按截断处理（恰好 4096 字节也显示 `... truncated ...`）。`aquarium` 的 `psinfo`+`sysinfo` 不是原子快照，默认只显示当前 UID 最多 8 条鱼，磁盘增量气泡每帧最多 3 个。`maze` 只在内存中保存进度，同一 seed 与动作序列结果一致，没有存档；`life` 固定 40×12 网格与三种图案，最多 100 步；动画用 `pause()` 让出 CPU，不承诺实时帧率。
- **`pwd` 没有 `getcwd` 可用**：它用 `.` 与各级父目录的 `(dev, ino)` 逐层还原路径，不改变工作目录。工作目录已被删除、父目录不可读或不可进入、目录项读取出错、路径超过 `MAXPATH`（128 字节）或层级深到无法用相对路径回到根（约 42 层）时，它打印诊断并返回 1，不会输出猜测或截断的路径。目录可搜索但不可读时 `chdir` 能成功而 `pwd` 会失败。

---

## 声明

**开发阶段声明**：OnyxOS 处于活跃开发阶段，系统调用接口、磁盘格式与内部结构仍可能变动。当前不提供生产系统所需的稳定性、安全隔离强度与 POSIX 兼容性保证，也未在真实硬件上验证，请勿用于生产环境或存放敏感数据。

**凭据声明**：镜像预置 root / alice / bob 三个开发用账户，初始口令与用户名相同且公开固定。部署后应先用 `passwd NAME` 修改；在改密前不要将实例暴露给不可信用户或网络。

**数据声明**：`make clean` 或删除 `fs.img` 后重建会重置镜像内的账户与文件。运行测试同样会重新生成 `fs.img`，需要保留的数据必须先备份。

**兼容性声明**：磁盘格式随权限支持升级过 `FSMAGIC`。旧 inode 格式（`0x10203040`）的镜像会被内核明确拒绝；同为 `0x10203041` 但缺少账户文件的早期镜像会停在登录错误提示。两者都需备份数据后重建镜像，内核不会自动绕过认证。

**许可证与致谢**：本项目基于 **xv6-riscv**，其版权与许可证文本见 [`LICENSE.xv6`](LICENSE.xv6)。

> The xv6 software is Copyright (c) 2006-2024 Frans Kaashoek, Robert Morris, Russ Cox, Massachusetts Institute of Technology.

xv6 受 John Lions 的 *Commentary on UNIX 6th Edition* 启发，是 MIT 6.1810 的教学操作系统，参见 <https://pdos.csail.mit.edu/6.1810/>。本项目自身新增的代码以 MIT 许可证发布，见 [`LICENSE`](LICENSE)。
