# OnyxOS 开发手册

OnyxOS 是基于 xv6-riscv 的 64 位 RISC-V 操作系统。阶段按能力验收，批次按开发任务交付。历史记录中的 HachileiOS 和 miniOS 均为项目旧称。

## 开发进度

以主线 `975e3a2` 为基准，阶段一至四已完成。批次 14–19 已交付宿主工具、trace、check、DevLink、采样剖析与故障注入。批次 20 已交付 sleep、命令查找、rename/mv、Shell 条件执行与退出状态、shebang 和启动脚本。阶段五已完成整体验收，见[阶段五整体验收](#stage5-validation)。批次 21 已交付命令退出状态与输出错误（基础功能 A），批次 22 已交付用户态 `pwd`（基础功能 B），批次 23 已交付 `O_EXCL` 与最小 `cp`（基础功能 C），批次 24 已交付 `umask`（基础功能 D），批次 25 已交付目录重命名、`rename` 崩溃恢复用例与 Shell 的引号、变量和通配符，批次 26 已交付 `check` 页表物理页引用审计（16.2）、DevLink 流式 `exec`（17.3）、`prof` 细粒度采样（18）以及 `writei`/`dirlink`/`log_commit` 故障注入（19 第二批），批次 27（可选）已交付娱乐功能 `toy`（fortune、postcard、maze、aquarium、life 与 selftest）及可选镜像 `fs-toys.img`。项目已于 2026-12-21 发布首个正式版本 **v1.0.0**，并发布文档与封装版本 **v1.0.1**（见 [CHANGELOG.md](../CHANGELOG.md) 与 [ABOUT.md](../ABOUT.md)），后续方向级工作见[未完成部分实施计划](next-plan.md)。

构建入口和功能概览见[项目首页](../README.md)，开发环境、格式与提交要求见[贡献约定](../AGENTS.md)。下文验收结果对应各自记录的版本，计划章节中的命令和接口可能尚未实现。

## 阅读导航

**能力范围与阶段验收**　[OnyxOS 能力路线图](#minios-roadmap) · [阶段一进度与验证记录](#stage1-validation) · [阶段三验证接口与结果](#stage3-validation) · [阶段四：虚拟内存方向](#stage4-validation) · [阶段五整体验收](#stage5-validation)

**实施记录与回归**　[批次实施记录](#batches) · [功能检查修复日志（2026-10-05）](#functional-fixes-2026-10-05) · [项目完整性审计](#integrity-audit)

**开发计划与候选设计**　[未完成部分实施计划（批次 21 起）](next-plan.md) · [开发环境能力计划（批次 14–20）](#batch14-dev-experience-plan) · [基础功能完善设计](#basic-functions-design) · [娱乐功能开发设计：终端里的黑曜石游乐场](#entertainment-functions-design)

**早期批次设计**　[批次 5 实施计划](#batch5-plan) · [批次 11 计划：用户身份与权限（阶段三）](#batch11-plan) · [批次 13 计划：目录与容量的边界](#batch13-plan)

## 能力范围与阶段验收

<a id="minios-roadmap"></a>

### OnyxOS 能力路线图

日期：2026-10-04
评估基线：`7311917`（阶段三已完成）；本次选择阶段四虚拟内存方向。
状态：阶段一、二、三已实施并通过本地验收；阶段四选择虚拟内存方向，已实现并通过本地验收。
验证记录见 [阶段一验证接口与结果](#stage1-validation)、[阶段三验证接口与结果](#stage3-validation) 和 [阶段四验证接口与结果](#stage4-validation)。Linux CI 矩阵已配置，远端执行结果以 GitHub Actions 为准。

最新分支、PR、文档与功能复核见[项目完整性审计](#integrity-audit)。PR #4 的 portable-agent-os 是独立 Linux 实验，不是以下阶段的依赖或遗漏交付。

#### 1. 目标与范围

OnyxOS 已具备操作系统的核心基础功能：启动与中断、进程管理、抢占式调度、虚拟内存、文件系统、设备 I/O、管道和 Shell。它能够独立运行用户程序、管理资源并持久保存文件。

后续目标是先建立覆盖已有功能的持续验证，再补充交互控制和权限体系，最后按学习方向扩展内存、存储或网络。目标不是一次性实现 Linux，也不以 GUI、命令数量或展示效果作为完整性的标准。

每个实施批次必须明确：用户可观察的行为、系统调用语义、资源生命周期、并发规则、错误处理和验收测试。

#### 2. 当前能力与证据

| 领域 | 已有能力 | 主要代码 |
| --- | --- | --- |
| 启动与中断 | RISC-V 启动、异常处理、定时器与设备中断 | `kernel/start.c`、`kernel/main.c`、`kernel/trap.c`、`kernel/plic.c` |
| 进程与调度 | fork/exec/exit/wait/kill、多核、抢占、优先级和老化 | `kernel/proc.c`、`kernel/exec.c` |
| 内存 | 独立页表、用户/内核隔离、页分配、惰性分配、COW、匿名/文件私有映射 | `kernel/vm.c`、`kernel/mmap.c`、`kernel/kalloc.c` |
| 文件系统 | 文件与目录、硬链接、缓存、日志事务、崩溃恢复 | `kernel/fs.c`、`kernel/file.c`、`kernel/bio.c`、`kernel/log.c` |
| 设备与通信 | UART、VirtIO 磁盘、管道、锁和睡眠唤醒 | `kernel/uart.c`、`kernel/virtio_disk.c`、`kernel/pipe.c` |
| 用户环境 | Shell、重定向、管道、后台运行和常用命令 | `user/sh.c`、`user/` |
| 可观测性 | 进程、CPU 时间、内存、文件系统、磁盘 I/O 和内核日志 | `kernel/sysproc.c`、`kernel/sysinfo.h`、`user/ps.c`、`user/top.c` |

当前提供 50 个系统调用。默认资源配置包括最多 64 个进程、每进程 16 个文件描述符、3.125 MiB 文件系统镜像（3200 个 1 KiB 块，元数据 47 块）；这些是默认配置的上限，不能只提高常量而忽略内存、日志和缓存容量。

基线验证记录：

- 完整 `usertests`、三项崩溃恢复测试和 8 个宿主测试脚本回归用例通过。
- 单核/多核共 20 次日志恢复与 30 秒有界持续写入验证通过。
- 基线提交的 Linux、macOS CI 均通过：[运行记录](https://github.com/Miusdy/OnyxOS/actions/runs/36681083118)。macOS 当前仅验证构建。
- 阶段一将 `cowtest`、`kmemtest`、`priotest`、`waitxtest`、`cputest` 和 `mixstress` 纳入专用测试入口；阶段二增加 `sigtest`；阶段三增加 `idtest`、`permtest`、`privtest` 和真实登录/重启验证。

#### 3. 阶段一：补齐自动化验证（最高优先级）

目标：使现有能力的退化能够被 CI 稳定发现，作为后续功能的验收基础。

- [x] 为专用用户测试添加独立的宿主执行入口，支持超时、失败诊断和运行结果汇总。
- [x] 自动运行 `cowtest`、`kmemtest`、`waitxtest`、`cputest`、`priotest`。
- [x] 在 Linux CI 中增加 `CPUS=1` 和 `CPUS=3` 验证，按测试适用条件分配用例。
- [x] 增加多核 fork/exit/wait、管道读写、COW 写入、文件创建/删除的组合压力测试。
- [x] 保存失败时的串口输出、具体命令、CPU 配置与提交信息；设置任务级超时。
- [x] 核对 README 的功能声明、命令清单、运行限制和测试入口。

重点约束：当前 `priotest` 仅让两个子进程竞争，并比较高低优先级进程的 CPU 时间。在多核空闲情况下，两者可能同时运行，不能直接要求高优先级进程获得更多时间。先在单核验证竞争与老化，再设计工作进程数超过核心数的多核测试。统计测试也应使用合理误差范围，不能依赖主机固定运行速度。

主要改动位置：`.github/workflows/test.yml`、`test-xv6.py`、`test-harness.py`、各专用测试程序。

验收标准：

1. 所有适用用例在单核、多核配置下通过；开发阶段每种配置至少连续验证 10 次，不以自动重试掩盖失败。
2. 人为使某个测试返回失败或挂起时，CI 必须失败并保留可定位的日志。
3. 完整 `usertests` 和崩溃恢复测试继续通过；测试进程退出后不遗留 QEMU。

#### 4. 阶段二：信号与终端作业控制

目标：用户可以中断前台程序、管理后台任务，Shell 在子进程异常退出后仍可继续工作。

- [x] 设计并实现最小信号语义：待处理位、默认终止/停止/继续动作、用户处理器、屏蔽位及 `sigreturn`。
- [x] 定义信号在 fork/exec/exit、睡眠和系统调用期间的行为；原有 `kill(pid)` 保持“请求退出”兼容，新增 `signal(pid, sig)`。
- [x] 实现进程组、终端前台进程组和组信号；fork 继承进程组，因此管道进程共享作业归属。
- [x] 实现 Ctrl-C 对前台进程组投递 SIGINT；被中断的控制台读返回 `-1` 并丢弃未提交输入行。
- [x] 实现停止/继续状态、`waitpg` 状态报告，以及 Shell 内建 `jobs`、`fg PGID`、`bg PGID`。
- [x] `top` 默认持续刷新并可由 Ctrl-C 终止，同时保留显式轮数的有限运行模式。

接口约定：信号编号为 `SIGTERM=1`、`SIGINT=2`、`SIGKILL=3`、`SIGSTOP=4`、`SIGTSTP=5`、`SIGCONT=6`。`SIGKILL`、`SIGSTOP` 不可屏蔽或捕获；`SIGCONT` 不可屏蔽但可以捕获。处理器需显式调用 `sigreturn()` 恢复被中断寄存器。`SIG_DFL` 与 `SIG_IGN` 分别用 `(void (*)(int))-1` 和 `(void (*)(int))-2` 表示，避免合法用户代码地址 0 与默认动作冲突。用户处理器运行期间暂时屏蔽可屏蔽信号，返回时恢复原屏蔽位。`SIGINT` 默认终止整个前台作业组；`SIGTSTP` 默认停止，`SIGCONT` 恢复停止组。被信号打断的控制台读取返回 `-1`，不会自动重启。

作业控制当前是小型 Shell 接口：命令独立成组，管道成员继承组；`jobs` 显示组号，`fg PGID` 前台恢复、`bg PGID` 后台恢复。作业表容量为 16，命令需要显式提供 PGID；尚未实现 POSIX `sigaction` 结构、信号队列、登录会话、TTY 驱动行规程或后台终端读的 SIGTTIN 规则。

主要改动位置：`kernel/proc.h`、`kernel/proc.c`、`kernel/trap.c`、`kernel/console.c`、系统调用接口、`user/sh.c`、`user/sigtest.c`。

验收标准：Ctrl-C 能终止前台命令和前台管道，不误杀 Shell 或后台任务；停止/恢复行为可重复验证；阻塞进程能被正确唤醒；处理器返回后寄存器与用户栈正确恢复；子进程均可回收，无僵尸或资源泄漏。

2026-10-05 功能复查补充：修复已阻塞 `waitpg` 的停止通知、Shell 解析泄漏与语法错误退出，并补齐 `>>` 追加语义；新增真实终端回归见[功能检查修复日志](#functional-fixes-2026-10-05)。原 `sigtest` 的“先停止再等待”不足以覆盖交互式 Ctrl-Z 路径。

#### 5. 阶段三：用户身份与权限体系

目标：从所有进程共享同等权限的环境，发展为具有最小访问控制的系统。

- [x] 明确最小身份模型：UID/GID、特权身份，以及 fork/exec 的继承规则；复杂身份切换另行设计。
- [x] 为 inode 增加所有者和访问权限，并实现文件读写、目录搜索和目录修改权限检查。
- [x] 约束 `kill`、信号投递、`setprio`、设备节点创建等操作，防止任意进程控制其他身份的资源。
- [x] 增加最小账户管理与登录流程；认证设计需包含密码存储和失败处理，不能仅通过输入用户名切换身份。
- [x] 明确磁盘格式变更策略，更新 `mkfs`，对旧镜像提供明确拒绝或迁移路径。
- [x] 在保持现有统计工具可用的同时，定义跨用户查看进程和内核日志的权限边界。

实现边界：UID 0 为特权身份，fork 继承、exec 保留 UID/GID；只有实际 UID 和一个主组，无 saved-uid、setuid 位或补充组。文件权限按 owner/group/other 选唯一一档，已打开的文件描述符不因之后降权或 chmod 被撤销。进程控制仅同 UID 或 root；组信号只投递给有权限的成员，全部无权限返回 -1。设备节点创建、内核日志和密码回显控制仅 root；进程身份与统计对所有用户公开。

账户流程：init 启动 login，始终通过口令认证后进入 Shell。固定预置 root、alice、bob 三账户（初始口令同用户名，仅供开发调试），root 用 `passwd NAME` 改密。账户文件是 root:0600 的固定长度二进制数据库；PBKDF2-HMAC-SHA256、10,000 轮、每账户 16 字节随机盐；错误认证等待 1/2/4/8 秒，缺失或损坏账户拒绝登录。口令不回显，空值/超长/确认不一致均拒绝。哈希工作因子、固定账户和缺少完整会话隔离是当前的已知限制。

磁盘策略：`FSMAGIC=0x10203041`，旧 `0x10203040` 明确报旧 inode 格式并要求重建；不自动迁移。早期同格式但缺少账户文件的镜像同样拒绝登录，需备份数据后重建。`mkfs` 建立账户与私有主目录；改密原位以一次日志事务更新，不截断数据库。镜像扩至 3200 块，仍为单块位图，日志和缓存大小不变，已通过磁盘满及崩溃恢复测试。

主要改动位置：`kernel/proc.h`、`kernel/fs.h`、`kernel/stat.h`、`kernel/sysfile.c`、`kernel/sysproc.c`、`mkfs/mkfs.c`、`common/auth.c`、`user/login.c`、`user/passwd.c`、`user/privtest.c`、`test-auth.py`、`test-stage3.py`。

验收标准：至少两个不同身份的进程不能越权读写文件、修改目录、终止或调优对方进程；权限可持久保存；fork/exec 后身份正确；失败路径无引用计数或锁泄漏；特权操作有明确测试。原有回归在明确的测试身份下继续通过。

验收结果：单核/三核专用集合、完整 `usertests`、三项崩溃恢复、登录/改密/重启持久性均通过；跨身份权限自检在每种配置连续通过 10 轮。宿主测试 21 项和 18 组 PBKDF2 参考向量通过。详见 [阶段三验证记录](#stage3-validation)。

#### 6. 阶段四：按学习方向扩展

下列能力属于后续候选，不要求全部完成后才能视为可用系统。完成阶段一后，可根据目标选择一条方向；每个子项单独设计和验收。

| 方向 | 建议顺序与范围 | 关键依赖及验收 |
| --- | --- | --- |
| 虚拟内存（本批选择） | 匿名 mmap/munmap → 文件私有映射 → 映射页按需加载，已实现 | 单核/三核各 10 轮专项及完整回归通过；接口见[阶段四验证记录](#stage4-validation) |
| 开发环境（进行中） | 宿主镜像检查/写入与符号化 → 系统调用追踪 → 内核不变式检查 → DevLink 热重载 → 采样剖析与故障注入 | 每批独立验收；不新增第三方依赖，验收矩阵见[开发环境能力计划](#batch14-dev-experience-plan) |
| 文件系统（进行中，子项一） | 目录与容量边界 → VFS/挂载 → `/proc` 等伪文件系统 | 先明确磁盘格式与接口边界；验证大文件、磁盘满、挂载路径和崩溃恢复，不能只增加 `FSSIZE` |
| 网络 | QEMU 网卡驱动 → ARP/IPv4/ICMP → UDP/socket → TCP | 验证收发、边界检查、超时、丢包及资源回收；TCP 作为独立的大批次 |
| 用户线程 | 共享地址空间线程 → 线程退出/等待 → 用户同步原语 | 先重新审查 COW 和页表代码的单线程假设、并发解除映射及多核 TLB 同步；以压力测试验证 |
| 内存压力 | 内存不足错误路径 → 页面回收设计 → 可选 swap | 必须先具备回收策略、页面状态和可控压力测试；不把 swap 当作近期必需功能 |

- [x] 匿名 `mmap`/`munmap`、只读/读写权限、区域管理与部分解除映射。
- [x] 普通文件私有映射、独立文件引用和按页读取。
- [x] 匿名/文件页按需加载、fork COW、exec/exit 回收、失败回滚及单核/多核验收。

本批范围与接口：`mmap`/`munmap`（系统调用 47/48），支持只读/读写的匿名与普通文件私有映射。映射区域位于 1–2 GiB，必须位于现有堆之后，`sbrk` 不得与现存映射重叠；每进程最多 16 个区域、单次最多 64 MiB。匿名页首次访问清零，文件页首次访问读取；私有修改不写回。关闭 fd/unlink 后映射引用有效；fork 的驻留可写页使用 COW，未驻留页独立加载，exec 成功与 exit 释放全部映射。解除映射支持首尾裁剪和中间拆分，槽不足时不修改原映射。

本批明确不包含 `MAP_SHARED`、写回、可执行映射、`mprotect`、固定地址、ELF 按需执行、页面回收或 swap。文件变化与 EOF、锁和 I/O、资源上限及错误语义见[阶段四验证记录](#stage4-validation)。其余方向保持候选状态，不同时重写多个子系统。

验收入口：`mmaptest` 已纳入单核/三核 `dedicated` 与 Linux CI；覆盖 COW、保护/越界访问、解除映射、文件偏移/EOF、冷映射系统调用缓冲区、映射表满时的失败回滚、并发与 OOM 后资源回收。最终本地结果见阶段四验证记录。

目录与容量边界已开始（子项一）：计划、现况调研与六组自检见[批次 13 计划](#batch13-plan)，验收入口是 `fslimit`（已纳入单核/三核 `dedicated`）。该子项只把既有边界变成有测试的事实，不改磁盘格式、不改既有语义，也不调整 `FSSIZE`。

开发环境方向已完成（批次 14–20）：宿主工具 `tools/onyxfs.py`、`tools/symbolize.py` 与 `test-tools.py` 能在不改内核、不改磁盘格式的前提下离线检查镜像、符号化地址，并把一个普通文件写进干净镜像；其后的 trace、check、DevLink、采样剖析、故障注入与 Shell 可用性均已交付。各批范围与验收见[开发环境能力计划](#batch14-dev-experience-plan)与[批次实施记录](#batches)。

#### 7. 实施与交付规则

1. 推荐主线为：自动化验证 → 信号与作业控制 → 身份与权限。可选扩展按目标另行选择，不同时大规模重写多个子系统。
2. 每批先写清接口、并发不变式和错误语义，再实现功能与测试。接口和实现必须在同一批次内保持可用。
3. 变更共享结构体、系统调用或磁盘格式时，同时更新用户程序、镜像生成工具和兼容性说明。
4. 每批完成后执行适用专用测试、完整 `usertests` 和崩溃恢复测试；并发相关改动必须覆盖单核与多核。
5. 提交说明应包含问题、行为变化、测试结果和仍有限制；通过验收后才能将本文对应事项标为完成。
6. 不承诺未经验证的实时性、安全隔离强度、POSIX 兼容性或真实硬件支持。

#### 8. 本批的具体交付（已完成）

本仓库已完成阶段一、阶段二和阶段三，并实现阶段四所选的虚拟内存方向，已交付以下内容：

- 专用用户测试的自动执行入口及错误路径回归用例。
- 单核/多核 CI 配置，以及适用于不同核心数的调度测试。
- 可定位失败的日志和测试汇总。
- 与实际代码一致的 README 验证说明。
- 最小信号 syscall、用户态返回恢复、进程组及前台终端信号投递。
- Shell 的 `jobs`、`fg`、`bg` 与信号/作业状态自检 `sigtest`。
- UID/GID、inode 权限与持久化、跨用户进程控制和设备/日志特权边界。
- 认证登录、root 改密、私有主目录、`whoami` 和明确的账户限制。
- 双身份拒绝测试、跨页进程统计测试、认证/持久性及镜像拒绝测试。
- 匿名/文件私有映射、映射页按需加载、COW 继承、部分解除映射及 `mmaptest`。

阶段一验收记录见 [阶段一验证接口与结果](#stage1-validation)。阶段二单核/三核专用集合、两种配置的完整 `usertests` 和崩溃恢复测试均已通过；`sigtest` 另在单核连续通过 3 轮。阶段三的接口、验收命令、结果和限制见 [阶段三验证记录](#stage3-validation)；阶段四选择虚拟内存方向，接口与验收见[阶段四验证记录](#stage4-validation)。

<a id="stage1-validation"></a>

### 阶段一进度与验证记录

#### 当前进度（2026-09-30）

阶段一的实现和本地验收已完成，本次交付包含测试程序、宿主执行入口、
Linux 单核/三核 CI、失败日志及文档。README 的当前进度、测试命令和后续
路线已同步；本批不包含信号、终端作业控制和用户权限。

| 交付项 | 状态 |
| --- | --- |
| 6 个专用测试及退出状态校验 | 已完成 |
| 多核调度竞争与组合压力测试 | 已完成 |
| 超时、错误路径回归、日志与 JSON 汇总 | 已完成 |
| Linux 1/3 核 CI、macOS 构建及任务超时 | 已配置 |
| 本地连续验收、完整回归与崩溃恢复 | 全部通过，详见下表 |
| README 与路线图同步 | 已完成 |

代码交付目标为 `Miusdy/HachileiOS` 的 `main` 分支（远端 `hachi`）；远端
CI 结果见 [GitHub Actions](https://github.com/Miusdy/HachileiOS/actions/workflows/test.yml)，
本文的通过记录均为本地验收结果。

#### 验证接口

本批不改变系统调用或磁盘格式。`testrun PROGRAM [ARG...]` fork/exec 一个
测试并 wait，输出 `TEST RESULT PROGRAM STATUS`；exec/wait 失败和子进程
非零退出均失败。宿主还要求程序自己的 OK 行，拒绝 panic、FAIL、MISMATCH。
结果标记必须在本次命令之后出现，并等到 Shell 返回；超时和 QEMU 提前退出
直接失败，不重试。每项专用测试使用新镜像，崩溃恢复重启复用被测镜像；
不要并行运行共享同一工作目录的测试。

`--cpus` 显式传给 make；`--repeat` 是连续验收次数，任意失败即停止。
每个 QEMU 会话保存串口及启动参数、来宾命令、CPU 数和 Git 提交/脏状态；
每次宿主运行另存 JSON 汇总。异常退出在 finally 中终止 make/QEMU 进程组。

调度测试单核使用一对竞争者，多核使用每核一对（工作进程多于核心数），
通过管道屏障准备好所有工作进程，以同一个 uptime 截止时间竞争。
比较两组总 CPU 时间，每个低优先级进程必须获得时间；不要求固定倍率。
统计测试保留 tick 容差，不使用宿主运行速度作为断言。

mixstress 每轮并发运行 6 个工作进程，各自反复 fork 子进程，通过超过管道
容量的数据传输触发阻塞和 copyout/COW，写入并读回独立文件，然后 unlink。
父进程检查 COW 原始内容、子进程状态；最外层回收全部工作进程并验证文件系统
块/inode 回到基线。每轮文件名互不冲突，结束前 sync；任何资源获取失败
立即报告失败，由宿主关闭整个虚拟机，避免错误路径后台进程影响下一用例。


#### 本地验收记录（2026-09-30）

基线 `31342e4` 加本批工作区修改；RISC-V GCC 14.2.0、QEMU 10.2.1。

| 验证项 | 结果 |
| --- | --- |
| `python3 tests/test-harness.py` | 19 项通过，含真实宿主进程的失败/挂起注入 |
| `./tests/test-xv6.py dedicated --cpus 1 --repeat 10` | 60/60 通过，无失败重试 |
| `./tests/test-xv6.py dedicated --cpus 3 --repeat 10` | 60/60 通过，无失败重试 |
| `./tests/test-xv6.py usertests --cpus 1` | 完整套件通过，347.225 秒 |
| `./tests/test-xv6.py usertests --cpus 3` | 完整套件通过，347.529 秒 |
| `./tests/test-xv6.py crash --cpus 1` | 日志、孤儿文件、孤儿目录恢复均通过 |
| `./tests/test-xv6.py crash --cpus 3` | 日志、孤儿文件、孤儿目录恢复均通过 |
| 真实 QEMU 错误路径 | `testrun missingtest` 返回 127 被判失败；`testrun cat` 阻塞被判超时；两次退出后进程组均不存在 |
| 构建与静态检查 | `-Wall -Werror` 构建、clang-format 21.1.8 全树检查、`git diff --check` 通过 |

宿主错误路径测试同时覆盖“OK 后非零退出”、缺少 OK、缺少 Shell 返回、
过期成功行、panic/FAIL/MISMATCH、QEMU 提前退出、失败日志和汇总、首次失败
停止重复运行。`cputest`、`waitxtest` 现在以非零状态报告失败；`kmemtest`
检查每次子进程的回收结果。

验收摘要保存在本地 `test-results/`（已由 `.gitignore` 排除，不随代码提交；
CI 的串口日志和汇总由工作流上传为构建产物）：

- 单核专用：`1790772246245209651-summary.json`
- 三核专用：`1790772507602385513-summary.json`
- 单核完整：`1790772742831213681-summary.json`
- 三核完整：`1790773090093774861-summary.json`
- 单核恢复：`1790773462536992656-summary.json`
- 三核恢复：`1790773465297687454-summary.json`
- 真实 QEMU 错误路径：`injection/results.json`，同目录保留串口和命令元数据。

最初在受限沙箱中执行恢复测试时，本地 QMP 套接字被禁止创建，QEMU 未能启动。
该环境失败保存在 `1790773437659300196-summary.json`；获得权限后重新执行
两种配置的恢复测试并通过。没有把该环境失败删除或当作测试通过。

Linux CI 已配置单核/三核矩阵、30 分钟任务超时和 always 上传日志；macOS
保持构建验证并设置 15 分钟上限。推送会触发远端工作流；其结果需单独核对，
不能由本地验收推断。信号、终端作业控制和用户权限仍属后续批次。

<a id="stage3-validation"></a>

### 阶段三验证接口与结果

日期：2026-10-03。实施基线为 main `9b42dfd`，补齐批次 11 的第四、五批，并保留前三批的身份和 inode 权限实现。远端最终结果以本变更的 GitHub Actions 为准。

#### 环境与入口

本地 macOS ARM64，RISC-V GCC 16.2.0、QEMU 11.1.2、Python 3.12.14；格式化与 Linux CI 使用 clang-format 21 系列。宿主 Python 3.9 不支持 `unittest.enterContext`，宿主测试要求 Python ≥ 3.11。本地使用 `python3.12`，以下 `python3` 均指符合版本要求的解释器。

```sh
make kernel/kernel fs.img
python3 tests/test-harness.py
python3 tests/test-auth.py
python3 tests/test-xv6.py dedicated --cpus 1
python3 tests/test-xv6.py dedicated --cpus 3
python3 tests/test-xv6.py usertests --cpus 1
python3 tests/test-xv6.py usertests --cpus 3
python3 tests/test-xv6.py crash --cpus 1
python3 tests/test-xv6.py crash --cpus 3
python3 tests/test-xv6.py privtest --cpus 1 --repeat 10
python3 tests/test-xv6.py privtest --cpus 3 --repeat 10
python3 tests/test-stage3.py --cpus 1
python3 tests/test-stage3.py --cpus 3
```

这些测试会重建 `fs.img`，有数据时先备份。同一 checkout 共享镜像，不得并发运行 QEMU 测试。串口日志、命令、CPU 配置、提交和工作区状态保存在 `test-results/`，该目录不进入版本控制。CI 在两个 CPU 配置中运行宿主测试、参考哈希、真实登录、专用集合、完整 usertests 和崩溃恢复，并上传日志。

#### 验收映射

| 路线图要求 | 实现与验证证据 |
| --- | --- |
| UID/GID、特权身份、继承 | `idtest`：降权、禁止提权和切换其他身份、边界值、fork/exec 保留身份；真实登录分别得到 UID 1001/1002 |
| 文件和目录权限 | `permtest`：owner/group/other 不回退、目录读/搜索/修改、执行位；实际 alice/bob 会话双向拒绝读取、写入，拒绝越权删除；重启后检查内容、UID 和 0600 权限 |
| 进程与设备控制 | `privtest`：两不同 UID 同时存在，重复拒绝 kill/signal/killpg/setprio/setpgid/tcsetpgrp，验证同 UID 和 root 正向操作、混合组只投递有权限成员、普通用户 mknod/chown/ttyecho 拒绝 |
| 账户与认证 | login 始终认证，密码不回显；错误口令、未知用户、超长口令、确认不一致拒绝；连续失败 1/2 秒退避，Ctrl-C 不能缩短等待；root 改密后旧口令拒绝，新口令重启后仍可用 |
| 密码存储 | 每账户独立 16 字节宿主随机盐；PBKDF2-HMAC-SHA256 10,000 轮；18 组密码/盐组合与 Python hashlib 完全一致，涵盖 55/56/63 字节边界；数据库 root:0600，普通用户不能读取或给它建立硬链接 |
| 磁盘兼容性 | 实际将测试镜像 magic 改成旧值，启动明确拒绝；账户文件权限错误或截断损坏时拒绝登录，无 root Shell 回退；测试结束恢复镜像 |
| 统计和日志边界 | UID/GID 随 psinfo 返回，统计公开、klog 仅 root；普通用户 ps 可用；实际填充超过 56 个进程，验证第二快照页、两种 copyout 失败及临时页回收 |
| 资源与回归 | 失败路径循环 128 次；子进程均回收；原有 COW/内存/调度/信号/压力测试继续通过；非 root 前台 top 可被真实 Ctrl-C 终止且 Shell 保留身份 |

进程权限判断与目标操作持同一 `p->lock`。组成员可并发变化，因此投递时逐个重新判定 UID；组内至少一个允许成员被投递返回 0，无允许成员返回 -1。终端中断使用记录的前台 UID，不读取碰巧运行的进程身份。

`psinfo` 每项 72 字节，两页分别分配、失败逐一回收；不依赖物理连续性。账户数据库 212 字节，`passwd` 保持固定大小、不先 truncate，以一次 filewrite 日志事务更新；`/etc/pwlock` 防止并发改密。崩溃遗留锁需 root 检查并删除。

#### 本地结果

| 集合 | CPUS=1 | CPUS=3 |
| --- | --- | --- |
| dedicated：10 个程序 | 全部通过 | 全部通过 |
| 完整 usertests（非 quick） | ALL TESTS PASSED | ALL TESTS PASSED |
| crash：日志、孤儿文件、孤儿目录 | 全部通过 | 全部通过 |
| privtest 连续 10 轮，无自动重试 | 10/10 | 10/10 |
| test-stage3：登录/持久性与无效镜像 | 全部通过 | 全部通过 |

宿主回归 21 项通过，PBKDF2 18 组独立参考组合通过。`usertests` 中故意触发的用户页错误、磁盘满、inode 耗尽是预期用例，最终以 `ALL TESTS PASSED` 为准。

本次还修复了 macOS 暴露的宿主清理问题：`crash()` 已停止 QEMU 后，退出上下文再次给同一进程组发信号可能得到 EPERM。`stop()` 现为幂等操作，并有专门的宿主回归；两种 CPU 的崩溃恢复实测通过。

#### 实现边界

- 固定预置 root/root、alice/alice、bob/bob，口令公开，仅用于开发与测试；root 可改密，无账户增删、自助改密、setuid 位或 saved-uid。
- 哈希工作因子低于生产要求，非生产认证方案。客户机无安全随机源，每账户盐在构建时随机生成、改密时保留。
- 单终端，无完整 POSIX 会话、后台终端读 SIGTTIN 或跨登录会话的终端隔离；本阶段验收文件、进程控制与内核日志访问边界。
- 已打开的描述符继续有效，之后降权或 chmod 不撤销已有访问。进程统计公开，内核日志仅 root。
- 老 inode 镜像不自动迁移；同格式但缺少账户库也拒绝登录。重建前须自行保存旧数据。
- `FSSIZE=3200`、位图一块、日志/缓存大小未变。实际程序大小随工具链变化，容量通过完整磁盘满与写入回归验证。

<a id="stage4-validation"></a>

### 阶段四：虚拟内存方向

日期：2026-10-04。选择路线图中的虚拟内存方向，交付匿名映射、文件私有映射和映射页按需加载。文件系统、网络、用户线程、页面回收/swap 是独立候选，本批未实施。

#### 接口与边界

```c
#include "kernel/types.h"
#include "user/user.h"

void *mmap(void *addr, uint64 length, int prot, int flags, int fd, uint64 offset);
int munmap(void *addr, uint64 length);
```

- 系统调用号 47、48；`mmap` 失败返回 `MAP_FAILED`，`munmap` 失败返回 -1、成功返回 0。
- `addr` 必须为 0，地址由内核在 `[1 GiB, 2 GiB)` 区间按 first fit 选择，空洞可复用。`sbrk` 不能越过现存映射的起点；无映射时仍保留原来的大范围惰性堆。选择映射地址时跳过现有堆，堆已超过映射区时创建失败。ELF 加载检查 trapframe 边界。
- 每进程最多 16 个映射区域，每次映射长度为 1 字节至 64 MiB，向上取整到 4096 字节页。页粒度保护意味着最后一页在映射长度之外的字节仍可访问。
- `prot` 支持 `PROT_READ` 或 `PROT_READ | PROT_WRITE`。所有映射不可执行；不支持 `PROT_NONE`、仅写保护、`PROT_EXEC`、`mprotect` 或固定地址映射。
- 匿名映射使用 `MAP_PRIVATE | MAP_ANONYMOUS`、`fd=-1`、`offset=0`。建立映射不分配数据页；首次读写分配零页。
- 文件映射使用 `MAP_PRIVATE`、可读的普通文件描述符和页对齐偏移。拒绝目录、设备、管道和仅写 fd；请求的字节范围不得超过文件系统 `MAXFILE * BSIZE` 的寻址上限，校验后才向上取整到页，因此最大文件最后半页可以映射。可读 fd 允许建立私有可写映射，修改只保留在进程内存中。
- 文件页首次访问时读取对应 inode，不改变 fd 的文件位置。文件末尾所在页的剩余部分填零；整页起点位于 EOF 之后则缺页失败。用户指令访问失败以 -1 状态退出；系统调用拷贝返回失败或短读写；文件缓冲区预加载可能在实际传输前返回 -1（包括请求范围触及 EOF 后冷页的情况），详见下文。
- 已加载的文件页是私有副本，不随之后的文件写入或截断更新；未加载页按缺页当时的文件内容及长度读取。因此不承诺映射是某一时刻的完整文件快照。没有共享页缓存、`MAP_SHARED`、写回或 `msync`。
- `munmap` 的起点必须页对齐，长度向上取整，范围必须完全位于同一现存区域。支持整个区域、首部、尾部和中间拆分；中间拆分需要一个空区域槽，槽不足时保持原映射不变。跨区域、空洞、重复解除或溢出均返回 -1。
- ELF 程序段仍由 `exec` 预先加载；本批的按需文件读取针对 `mmap`，不包含 ELF 按需执行或 swap。

#### 生命周期、并发与失败处理

- 每个文件区域持有一个独立文件引用，关闭原 fd 或 unlink 不使映射失效。区域拆分增加引用，完整解除、exec 成功及 exit 释放引用；最后一个引用释放后，已 unlink 的文件可正常回收。
- fork 复制区域描述；已驻留的可写页复用 COW，只读页共享但不可升级为可写。未驻留页在各进程首次访问时独立加载。内核 `copyout` 同样触发 COW。
- fork 逐区域复制页表，只有所有复制成功后才持有文件引用。失败时清除子进程已复制的叶映射，`freeproc` 回收剩余页表；父进程可以继续写入，遗留的独占 COW 标志由已有快捷路径处理。
- exec 构建新地址空间失败时保留旧映射；成功时释放全部旧映射。exit 在进入僵尸状态之前解除映射和文件引用，wait 回收其余页表。
- 仍遵循一个进程只有一个执行线程的模型。区域发布、映射页表插入和解除在 `p->lock` 内完成，以配合其他核上的进程统计读取；不支持共享地址空间线程。返回用户态时 trampoline 的 `sfence.vma` 清除本核旧转换，无需跨核线程 TLB shootdown。
- 文件缺页可以睡眠。用户陷阱先保存 cause/地址，再开启中断，避免 I/O 睡眠期间陷阱寄存器被覆盖。`read`/`write` 和 `wait`/`waitx`/`waitpg` 在获取 inode、管道、控制台或等待锁之前预加载相关文件映射页，避免递归锁和持自旋锁睡眠。其他用户拷贝路径在无锁处加载；未来新增持锁用户拷贝也必须遵循该约定。
- `psinfo.sz` 包含堆/程序大小与映射区域长度，RSS 包含映射区驻留页；`sysinfo.vmfaults` 记录成功按需加载的页。
- 物理页不足时返回错误或终止缺页进程，不 panic；缺页分配失败不发布叶映射。已分配的空中间页表保留至 exec/exit，解除映射立即释放数据页。本批不引入页面回收或 swap。
- I/O 缓冲区预加载可以在实际传输之前失败；已预加载的页留在原映射中供后续访问，数据传输尚未开始。原有普通缓冲区的短读写规则保持不变。

#### 验收入口

`mmaptest` 已加入 `test-xv6.py dedicated`，现有 Linux CI 的单核/三核矩阵会自动执行。测试始终通过认证后的 root Shell 运行。

```sh
python3.12 tests/test-harness.py
python3.12 tests/test-auth.py
python3.12 tests/test-xv6.py mmaptest --cpus 1 --repeat 10
python3.12 tests/test-xv6.py mmaptest --cpus 3 --repeat 10
python3.12 tests/test-xv6.py dedicated --cpus 1
python3.12 tests/test-xv6.py dedicated --cpus 3
python3.12 tests/test-xv6.py usertests --cpus 1
python3.12 tests/test-xv6.py usertests --cpus 3
python3.12 tests/test-xv6.py crash --cpus 1
python3.12 tests/test-xv6.py crash --cpus 3
CPUS=1 python3.12 tests/test-stage3.py
CPUS=3 python3.12 tests/test-stage3.py
```

专用用例覆盖：参数与溢出拒绝、映射表耗尽和拆分回滚、零填充与惰性分配、用户/内核 COW 写入、越界/解除后/只读页访问、偏移与 EOF、私有修改不写回、冷文件页作为同 inode I/O 和管道缓冲区、冷 wait 输出、文件拆分偏移及 120 轮文件引用回收、close/unlink 后访问、映射中的 exec 参数、exec/exit 回收、6 个并发进程的映射压力，以及 128 MiB 数据页需求下的 OOM 退出与恢复。

#### 本地结果

本地 macOS ARM64，RISC-V GCC 16.2.0、QEMU 11.1.2、Python 3.12.14；clang-format 21.1.8 全树检查及 `git diff --check` 通过，内核与用户程序以 `-Wall -Werror` 构建通过。

| 集合 | CPUS=1 | CPUS=3 |
| --- | --- | --- |
| mmaptest 连续 10 轮，无自动重试 | 10/10 | 10/10 |
| dedicated：11 个程序 | 11/11 | 11/11 |
| 完整 usertests（非 quick） | ALL TESTS PASSED，137.34 秒 | ALL TESTS PASSED，139.305 秒 |
| crash：日志、孤儿文件、孤儿目录 | 全部通过 | 全部通过 |
| 阶段三登录/改密/持久性/无效镜像回归 | 全部通过 | 全部通过 |

宿主错误路径回归 21 项通过，PBKDF2 的 18 组参考向量通过。负向测试中的非法用户访问、OOM、磁盘满和 inode 耗尽诊断是预期输出，以程序退出状态及最终成功标记验收。测试结束后无遗留 QEMU 进程。

完整回归曾发现固定 1 GiB 堆上界破坏原有 `lazy_alloc`；最终实现改为仅阻止堆增长越过现存映射，并重新完成上述全部客户机验收。没有修改或跳过原有 usertests 来适配该限制。

最终专项汇总：`1791079461015535000-summary.json`（单核）、`1791079485758205000-summary.json`（三核）；完整 usertests 汇总：`1791079561228562000-summary.json`（单核）、`1791079703838838000-summary.json`（三核）。原始串口记录、CPU 配置和 JSON 汇总由测试框架保存在 `test-results/`（不入库）。远端 CI 状态以 GitHub Actions 为准，本地验收不代表远端 CI 已通过。

后续完整性审计补充了最大文件（266 KiB）完整映射与最后半页的回归，并修复长度过早取整导致的拒绝；本次复测结果见[项目完整性审计](#integrity-audit)。

<a id="stage5-validation"></a>

### 阶段五整体验收

范围：批次 14–20 全部交付后，对开发环境能力（宿主工具、trace、check、DevLink、采样剖析、故障注入）和 Shell 可用性（`rename`/`mv`、`sleep`、命令查找、`$?`、`&&`/`||`、shebang、`/etc/rc`）做一次整体验收。本次只补齐 20.3 的 shebang 与 `/etc/rc`，其余能力各自的验收记录见[批次实施记录](#batches)。

环境：macOS 27.2.1（arm64）、QEMU 11.1.4、riscv64-elf-gcc 16.2.0、Python 3.12.16、clang-format 21.1.8。

命令：`make test`，即 `test-common` → `test-guest CPUS=1` → `test-guest CPUS=3`，串行执行。

| 项目 | CPUS=1 | CPUS=3 |
| --- | --- | --- |
| `test-harness.py` | 21 项通过 | 同左（宿主，不分核） |
| `test-auth.py` | 1 项通过 | 同左 |
| `test-tools.py --qemu` | 38 项通过 | 同左 |
| `test-stage3.py` | 2/2（`test_login`、`test_invalid_images`） | 2/2 |
| `test-shell.py` | 8/8（syntax / memory / append / jobs / lookup / sleep / status / script） | 8/8 |
| `test-xv6.py dedicated` | 17 项全部 PASS | 17 项全部 PASS |
| `test-devlink.py` | 8 项全部 PASS | 8 项全部 PASS |
| `test-xv6.py usertests` | `ALL TESTS PASSED`，128.6 秒 | `ALL TESTS PASSED`，125.1 秒 |
| `test-xv6.py crash` | PASS，5.2 秒 | PASS，5.4 秒 |

`dedicated` 中最慢的三个用例（单核 / 三核）：`fslimit` 27.1 s / 27.3 s、`tracetest` 16.2 s / 16.4 s、`priotest` 7.3 s / 7.4 s，其余均低于 7 秒；与批次 13 后的基线对照没有可见回退。

本次新增的 `script` 用例覆盖：启动脚本在登录前创建 `/tmp`、`/etc/rc` 为 root 所有且模式 `0755`、`sh file`、shebang 直接执行、解释器参数顺序、脚本退出状态，以及不可执行、相对解释器、空解释器、嵌套脚本四类拒绝。

未执行：Linux CI 的单核/三核矩阵与 macOS CI 构建。按 `AGENTS.md`，macOS 本地通过不能代替 Linux 完整回归，合并前以 PR 的 CI 结果为准。

## 实施记录与回归

<a id="batches"></a>

### 批次实施记录

本文件按提交顺序记录每个实施批次的原始设计、改了哪些文件、以及为什么那样取舍。
它从仓库首页 `README.md` 拆出，以免首页被历史细节淹没；功能总览仍在
[README](../README.md)，能力边界与验收入口见 [开发文档索引](README.md)。

批次编号是提交历史的顺序编号，与路线图里的“阶段”不是同一套编号，两套编号不能直接对应，批次编号的空缺也不表示漏合并。

##### 批次 1 — 进程与内存可观测性

**`psinfo()` 系统调用（`SYS_psinfo = 23`）**

- 原型：`int psinfo(struct psinfo *buf, int max);`
- 在内核中**一次性快照整个进程表**到两个独立的 `kalloc` 页，释放锁后按实际条目数 `copyout` 给用户，返回写入的条目数。
- 布局定义在 `kernel/psinfo.h`，被内核和用户态**共同包含**，因此两边的结构体布局必须完全一致。

| 字段 | 含义 |
| --- | --- |
| `uid` / `gid` | 进程身份与主组；统计对所有身份可见 |
| `pid` / `ppid` | 进程号 / 父进程号 |
| `state` | `PSTATE_UNUSED` … `PSTATE_ZOMBIE`（包含 `PSTATE_STOPPED`，数值与 `enum procstate` 对齐） |
| `sz` | 虚拟内存大小（**不是**常驻内存 RSS） |
| `rss` | 常驻内存大小：`va < sz` 的已映射页数 × `PGSIZE`（批次 4 加入） |
| `u_ticks` / `k_ticks` | 用户态 / 内核态累计 tick（批次 3 加入） |
| `name[16]` | 进程名，保证 NUL 结尾 |

`struct psinfo` 现为 72 字节。每个 4096 字节页放 56 条记录，最多 64 个进程需要两页；内核使用编译期断言保证容量。两页不要求物理连续，用户缓冲区仍是连续的记录数组。第二页分配失败及任一次 `copyout` 失败都会释放已分配的页。

**`freemem()` 系统调用（`SYS_freemem = 24`）**

- 原型：`uint64 freemem(void);` —— 返回空闲物理内存字节数。
- 实现为 O(1)：`kernel/kalloc.c` 中的 `kmem.nfree` 计数器在 `kalloc`/`kfree` 时增减。
- **参考实现** `freemem_walk()` 以 O(N) 遍历空闲链表，用于校验 O(1) 计数器（`free` 不直接使用它，它是对照组）。

**`ps` / `free` 程序**

- `ps` 把状态码翻译成可读字符串（`sleep` / `run` / `zombie` …）。
- `free` 用 `kernel/minios.h` 的 `MINIOS_MEM_TOTAL` 计算"已用"，以 字节 / KB / 页 三种单位输出。

---

##### 批次 2 — 内核日志与系统概览

**无锁日志环形缓冲区**（`kernel/printk.c`）

- 16 KiB 环形缓冲区，`printk` 的**每一个字符**都被复制一份进去。tee 点位于 `printk.c` 内部的 `kputc()`，**不在** `consputc()` —— 因此控制台的**输入回显不会被记入日志**。
- 刻意做成**无锁**：`panic()` 必须在不能获取任何锁的情况下也能记录日志。
- 写者先写字节、再用 **release** 存储发布写索引；读者用 **acquire** 加载索引，保证读到的字节已写完。

```c
static void
klog_putc(int c)
{
  uint64 w = __atomic_load_n(&klog_w, __ATOMIC_RELAXED);
  klogbuf[w % KLOGSIZE] = c;
  __atomic_store_n(&klog_w, w + 1, __ATOMIC_RELEASE);
}
```

**`klog()` 系统调用（`SYS_klog = 25`）**

- 原型：`int klog(char *buf, int max, uint64 *seq, uint64 *lost);`
- `*seq` 是**输入/输出游标**：绝对单调递增的字节索引，由用户态保存，因此**内核不需要为每个进程维护任何读取状态**。
- 游标被环形缓冲区覆盖时，通过 `*lost` 报告"永远看不到的字节数"。
- 读取时**不持锁**跨 `copyout`（`copyout` 可能触发缺页 → `kalloc` → `kmem.lock`）。

**程序**

- `dmesg` —— 用 in/out 游标分块排空环形缓冲区；有界轮数（`MAXROUNDS`）保证在内核持续打印时也能终止。
- `top [n]` —— 每轮 ANSI 清屏刷新，显示进程表 + 空闲内存 + uptime，默认持续刷新，可用 Ctrl-C 结束；指定 `n` 时刷新 n 次后退出。
- `neofetch` —— 一次性打印架构、CPU 上限、内存、进程数、uptime。
- `kernel/minios.h` —— 内核与用户态共享的系统常量（`MINIOS_MEM_TOTAL`）。

---

##### 批次 3 — CPU 时间统计

**内核侧**（`kernel/trap.c` 的 `clockintr()`）

定时器中断是**每个 hart 各自触发**的，而全局 `ticks` 只在 hart 0 上递增，因此不能用它来归属 CPU 时间。我们在每次时钟中断时，把这一格记到**当前 hart 上正在运行的进程**头上：

```c
struct proc *p = myproc();
if (p) {
  if (r_sstatus() & SSTATUS_SPP)
    __atomic_fetch_add(&p->k_ticks, 1, __ATOMIC_RELAXED);
  else
    __atomic_fetch_add(&p->u_ticks, 1, __ATOMIC_RELAXED);
}
```

- **用户态 / 内核态拆分**：用 `sstatus.SPP` 判断陷入来源（0 = 用户态，1 = 监督态）。
- **不需要 `p->lock`**：计数器只有一个写者（当前运行 `p` 的那个 hart），读者只需要一个单调快照，因此用 **relaxed atomic** 即可；在定时器中断里加自旋锁纯属浪费。
- **槽位复用要清零**：`allocproc()` 在 `found:` 处把两个计数器清零，否则回收的进程槽会继承上一个进程的时间。`kfork()` 不复制这两个字段，子进程从 0 开始。

**用户侧**

- `ps` 增加 `usr` / `sys` 两列（累计 tick）。
- `top` 额外维护上一轮快照，按 pid 匹配后输出增量 `dcpu` 与 `busy% = (du+dk)×100/elapsed`。pid 被复用时计数器会倒退，此时丢弃基线并显示 `-`。
- `cputest` —— 两阶段自检程序，把进程自身的时间统计与全局 `uptime()` 交叉验证：
  - **阶段 1（用户态密集）**：在用户态批量自旋，断言 `du ≈ elapsed`。
  - **阶段 2（内核态密集）**：批量调用较重的 `psinfo()`，断言 `sys` 占主导（用户程序永远无法达到 100% 系统时间，因为发起系统调用的循环本身就是用户代码）。

---

##### 批次 4 — 补齐三个观测盲点

批次 4 不引入任何新机制，只是把批次 1–3 已经铺好的骨架填完整，所以每一项都能独立验证。

**RSS：驻留内存大小**

`ps` / `top` 原先只能报 `sz`，即 `growproc()` 交出去的**虚拟**地址空间；在惰性分配下它会远大于实际占用。`struct psinfo` 新增 `rss` 字段，由 `kernel/vm.c` 的 `vm_rss()` 计算。

```c
uint64
vm_rss(pagetable_t pagetable, uint64 sz)
{
  uint64 acc = 0;
  if (pagetable == 0 || sz == 0)
    return 0;
  rsswalk(pagetable, 2, 0, PGROUNDUP(sz), &acc);
  return acc;
}
```

三个决定都能追溯到成本与正确性：

- **遍历页表树，而不是逐页调用 `walk()`。** 惰性 sbrk 下 `sz` 可以很大而几乎没有映射，按虚拟页循环的成本正比于 `sz / PGSIZE`；像 `freewalk()` 那样下降三级页表，成本只正比于真正映射的页数加上承载它们的页表页。
- **只统计 `va < sz` 的叶子。** 因此位于地址空间顶端的 trampoline 与 trapframe 页被自然排除；用户栈在 `sz` 之下，属于 RSS；栈保护页未被映射，自然不计入。
- **调用者持有 `p->lock`**（`psinfo()` 正是如此），因此遍历期间页表不会被拆掉；本函数只读。

> 阶段三加入 UID/GID 后，进程快照已扩展为两页，见前面的 `psinfo()` 接口说明。

**`waitx()` 系统调用（`SYS_waitx = 26`）**

- 原型：`int waitx(int *status, uint64 *utime, uint64 *ktime);`
- 语义等同 `wait()`，额外回填子进程整个生命周期的用户态 / 内核态 tick。三个指针都可以传 0。
- 子进程账目在 `kexit()` 中**冻结**到 `xutime` / `xktime`（位置紧邻既有的 `xstate`），由 `kwait()` 在仍持 `p->lock` 时读出。之所以必须冻结：`freeproc()` 会在父进程收割的瞬间把整个槽位清零，之后就无值可读。
- 冻结点刻意放在退出路径**全部清理之后**：`fileclose()` 与 `iput()` 都在内核态执行并已计入 `k_ticks`，父进程理应看到这部分开销。
- `allocproc()` 同时清零这两个字段，与 `u_ticks` / `k_ticks` 采用同一条理由：回收的槽位不得继承上个进程的账目。

**`fsinfo()` 系统调用（`SYS_fsinfo = 27`）**

- 原型：`int fsinfo(struct fsstat *st);` —— 布局定义在共享头 `kernel/fsstat.h`。
- 块用量是 **O(1)**：`balloc()` / `bfree()` 处增减 `fs_nused_blocks`，`ialloc()` / `ifree()` 处增减 `fs_nused_inodes`。这与 `kmem.nfree` 是同一套思路。
- **启动时用 `fscount_scan()` 校准一次**，把读数直接从磁盘扫出来的真值灌进计数器。计数器只维护增量，标定不可省；事务回滚可以让它偏高一格，重启即可清除。
- 同理保留 **O(N) 参考实现 `fscount_walk()`**，用于在之后校准/对照——与 `freemem_walk()` 的角色一致（它被导出但不被任何生产路径调用）。
- 用 relaxed atomic 而非自旋锁：分配点本身已在各自的锁（inode 锁、日志锁）之内，加锁反而有锁序反转风险。
- `total` 用 **`sb.size`（整盘块数）而非 `sb.nblocks`（数据块数）**：mkfs 把 boot / super / log / inode / 位图块也在同一张位图里标记为已用，用 `nblocks` 会重复扣减元数据并少报可用空间。

---

##### 批次 5 — 系统信息与运行时计数器

批次 5 先补齐批次 4 遗留的两个口径问题（`df` 的元数据口径、编译期 hart 数），再把新增的**事件计数**统一到一个系统调用下。

**`sysinfo()` 系统调用（`SYS_sysinfo = 28`）**

- 原型：`int sysinfo(struct sysinfo *info);` —— 布局在共享头 `kernel/sysinfo.h`。
- 与 `struct psinfo` 的关键差别：它是**单个结构体而非进程表快照**，因此**没有页大小约束**，可以随时追加字段。

| 字段 | 来源 |
| --- | --- |
| `ncpu_online` | 每个 hart 进入 `scheduler()` 前自增的计数器（`kernel/proc.c`） |
| `ncpu_max` | 编译期上限 `NCPU` |
| `mem_total` / `mem_free` | `PHYSTOP - KERNBASE` / `freemem()` |
| `disk_reads` / `disk_writes` | `virtio_disk_rw()` 入口，按读写分流（`kernel/virtio_disk.c`） |
| `bcache_hits` / `bcache_misses` | `bget()` 命中分支 / 需要取空槽的分支（`kernel/bio.c`） |
| `vmfaults` | `vmfault()` 中 `mappages()` 成功之后（`kernel/vm.c`） |

- **所有计数器都是 relaxed atomic，理由相同**：计数点已经在各自的临界区内（`bget()` 在 `bcache.lock` 内），而读者只要一个单调快照，在此加锁只会引入锁序反转风险。
- **`vmfaults` 计在成功映射之后**，因此它等于"新映射的页数"，可以直接与 `rss` 的增长对照；计在函数入口则会把 `va >= psz` 与 `ismapped()` 这两种无效调用也算进去。
- **`ncpu_online` 报的是"已进入调度器"的 hart 数**，不是 `-smp` 配置值：hart 0 因先完成设备初始化而最后到达。观测真实在线比回显一个编译期常量更有价值。

**`nmeta`：`df` 的数据块口径**

`struct fsstat` 增加 `nmeta`，由 `fsinfo()` 用 `sb.size - sb.nblocks` 得出 —— 这正是 mkfs 自己的算法（`nblocks = FSSIZE - nmeta`），复用它比在核心里重算 inode 块与位图块数更不容易漂移。`df` 现在同时打印"整盘"与"数据块"两组读数。

> 两种口径的 `free` 值必然相同：元数据块在同一张位图里被标记为已用，空闲块不可能落在元数据区。这不是打印错误。

**验证上的一个新情况**

`disk_reads` / `bcache_hits` 这类**事件计数没有可扫描的 O(N) 真值**，因此无法沿用 `freemem_walk()` / `fscount_walk()` 那套对照法，只能靠同层恒真不变式（`hits + misses == bget()` 调用次数）与行为对照。这是本项目首个无法用参考实现校验的能力。

---

##### 批次 6 — 调度器优先级

批次 5 为止，本项目新增的每一个系统调用都是**只读**的。批次 6 引入第一个**写型**系统调用，并第一次改动调度语义 —— 这使它不同于前面所有批次：观测能力只读内核状态，随时可以整体回滚；而调度策略会改变每一个进程的运行机会。

**`setprio()` 系统调用（`SYS_setprio = 29`）**

- 原型：`int setprio(int pid, int prio);` —— **数值越小越紧急**，范围 `PRIO_HIGHEST`(0)..`PRIO_LOWEST`(9)，常量定义在共享头 `kernel/psinfo.h`。
- **权限检查**：阶段三已将优先级修改限制为同 UID 或 root，在目标进程锁内检查。
- **fork 不继承优先级**：`kfork()` 是逐字段复制而非 `*np = *p`，所以新进程从 `PRIO_DEFAULT`(5) 开始。这让"每个进程起点平等"成为可预测的语义，也让优先级只能通过显式 `setprio` 改变。

**调度器：单遍择优 + 老化**

`struct proc` 增加两个字段：`prio`（静态，由用户设置）与 `cur_prio`（动态，调度器实际比较的值）。`scheduler()` 从"取第一个 `RUNNABLE`"改为"取 `cur_prio` 最小者"，并在**同一次扫描**中给每个仍可运行却未被选中的进程把 `cur_prio` 减一 —— 这就是老化。

每次扫描会降低可运行进程的 `cur_prio`，被选中的进程在切换前将其重置为静态 `prio`。持续等待的进程因此逐渐提高调度优先级，`PRIO_AGING_FLOOR` 限制下降范围。实际等待还取决于可运行进程数、并列顺序和各核扫描时机，不能承诺每 10 轮必然获选或固定的实时性上界。

三个值得写下来的工程决定：

1. **为什么老化不是可选项**：`kernel/trap.c` 每个 tick 都调用 `yield()`，因此调度器每 tick 重新择优。纯静态优先级意味着低优先级进程只能在高优先级进程全部阻塞时才运行 —— 在 `usertests` 那种并发子进程密集的负载下，这会直接表现为间歇性失败。
2. **择优与老化合并成一遍**：唯一后果是"被选中者自己也被减了一"，而它在切换前会被重置，所以结果与两遍扫描等价，却省掉一次 O(NPROC) 遍历。
3. **`best` 指针必须重新校验**：`proc` 数组是静态的，指针始终有效；但选中后必须**重新持锁确认 `state == RUNNABLE`** —— 该进程可能在这一遍扫描期间睡眠、退出，甚至其槽位已被回收复用。这是 `scheduler()` 里唯一容易写错的地方。

**自检**

`priotest` 让两个子进程各在用户态自旋相同的 tick 数，父进程把其中一个设为最紧急、另一个设为最松弛，再用 `waitx()` 比较两者的 CPU 时间。它同时断言两件事：紧急进程必须明显领先（优先级生效），且松弛进程必须拿到 CPU（老化生效）。**只看前者无法区分"调度正确"与"低优先级被饿死"。**

---

##### 批次 7 — 页状态表与分配器自检

`kalloc()` 原有的防护只看**参数**：指针是否页对齐、是否落在 `[end, PHYSTOP)` 之内。它看不见**所有权**错误 —— 同一页被 `kfree()` 两次时，该页会被同一张空闲链表串两次，之后 `kalloc()` 会把同一块内存交给两个不同的调用者，而现场毫无提示。批次 7 用一张每页 1 字节的状态表，把这种静默损坏变成即时 `panic`。

**状态表**（`kernel/kalloc.c`）

- `page_state[NPAGE]`，其中 `NPAGE = (PHYSTOP - KERNBASE) / PGSIZE` = 32768，即 **32 KiB**。
- 只有两个取值：`PAGE_FREE`（在空闲链表上）与 `PAGE_ALLOC`（已交出、未归还）。
- 两侧互为镜像：`kfree()` 要求当前是 `PAGE_ALLOC`，`kalloc()` 要求取出的页是 `PAGE_FREE`；任一不符即 `panic`。
- **成本与取舍**：32 KiB 是被描述内存的 0.025%。这是**调试设施**，生产内核不需要它 —— 保留它是本项目的刻意选择，换取"双重释放导致链表损坏"从静默故障变成立即停机。
- **不需要原子操作**：`page_state` 只在持有 `kmem.lock` 时被读写（`kalloc()`/`kfree()` 本就在锁内操作链表），因此它不引入新的同步开销。
- `kinit()` 先把整张表置为 `PAGE_ALLOC` 再调用 `freerange()`：于是"释放一个从未分配过的页"就只剩 `kinit` 自己这一次**合法**的 `ALLOC→FREE` 迁移，不必在 `kfree()` 里开特例。

**计数器与自检**

`kmem` 增加 `kalloc_calls` / `kfree_calls` 两个累计计数，`kinit()` 在 `freerange()` 之后清零，所以差值表示"自启动以来交出的页数"。`kalloc_stats()` 经 `sysinfo()` 导出三个新字段：

| 字段 | 含义 |
| --- | --- |
| `pages_total` | 全部物理页 = 32768，**含**从不归 `kalloc` 管的内核映像页 |
| `pages_live` | 已交出未归还的页数 = `kalloc_calls - kfree_calls` |
| `alloc_calls` | 累计 `kalloc()` 成功次数 |

`kmemtest` 交叉检查**两条互相独立**的会计路径：

1. **守恒律**：`mem_free`（来自 O(1) 的 `nfree` 计数）与 `pages_live`（来自调用计数）之和是一个常量 —— `nfree + live` 恒等于内核映像之后的页数 —— 所以分配前后必须完全不变。
2. **泄漏检测**：子进程 `sbrk` 64 页后退出，`pages_live` 必须回落到基线（容差 4 页）。

> ⚠️ 守恒律只能用**增量**判断，不能写成 `pages_live == pages_total - pages_free`：`pages_total` 含内核映像页而 `nfree` 不含，两者起点不同。这是本批次最容易写错的一处，`kmemtest.c` 的注释里也写明了。

**无法从用户态测试的部分**：双重释放检测会 `panic`，触发即整机停机，所以它只能靠代码审查与"临时改坏一处再跑"来验证。

---

##### 批次 8 — 写时复制 fork

原先的 `uvmcopy()` 在 fork 时逐页 `kalloc` + `memmove`：父进程有多少页，fork 就复制多少页。批次 8 让 fork 改为**共享父进程的物理页并把它们标记为只读**，第一次写才复制。批次 7 的那张每页状态表在这里从"两态标志"升级为**引用计数** —— 正是它当初被留下的理由。

**引用计数**（`kernel/kalloc.c`）

| 值 | 含义 |
| --- | --- |
| `0` | 在空闲链表上 |
| `1` | 已交出，独占 |
| `n > 1` | 被 n 个页表映射 |

- `kalloc()` 要求取出的页计数为 `0` 并置为 `1`；`kfree()` 要求计数非 `0`，减一后**只有归零才真正回链表**。已经归零的页再次释放会立即 `panic`；共享页只记录总引用数，不能识别某个持有者重复释放自己的引用，引用仍大于零时不保证立即报错。
- `kref()` 在 fork 使用的 `uvmcopyrange()` 里被调用：把引用计数加一。它 `panic` 而不让 `uchar` 回绕；`NPROC = 64` 保证一页最多被 64 个进程共享，所以 1 字节够用，不必用 `int` 让每页多占 3 字节。
- 计数器语义随之修正：`pages_live` 现在是 `kalloc_calls − pages_released`，**不是** `− kfree_calls`。共享页的 `kfree()` 只减引用、不回链表；若仍按 `kfree_calls` 计，`live` 会一路向下漂移，`mem_free + live` 这条守恒律就不再成立（`kmemtest` 正盯着它）。

**写时复制**（`kernel/vm.c`、`kernel/trap.c`）

- `uvmcopy()` 对**可写**页：先 `kref()`，再在子进程页表里以 `PTE_COW` 且清 `PTE_W` 映射，最后清掉父进程页表里的 `PTE_W`。对**只读**页（exec 载入的正文段）：只 `kref()`，不标 `PTE_COW` —— 写它仍然是错误，不会悄悄换来一份可写副本。
- 两侧都清掉 `PTE_W` 是这套方案的核心不变式：**只要引用计数 ≥ 2，就没有任何人能就地写这一页**。写触发 `scause = 15`，`cowfault()` 分配一份私有副本、改写 PTE，再 `kfree()` 掉本进程持有的那个引用。
- **内核也是写者**：`copyout()` 写入用户内存，因此必须走同一条路。若只处理用户态缺页，`read()`、`sysinfo()` 这类系统调用会把字节直接写进父进程的页里，fork 承诺的隔离就白给了 —— 这是最容易被漏掉的一处。
- `PTE_COW` 取 `1L << 8`：Sv39 把 PTE 的第 8、9 位留给软件。它在 `PTE_FLAGS`（`0x3FF`）之内，因此 `uvmcopy()` 复制 flags 时会顺带把它带过去 —— 这正是"一个已被共享的页再被 fork 时仍能继续 COW"的原因。

**独占页不拷贝**

`cowfault()` 里有一条快捷路径：若引用计数已是 `1`，说明共享它的那个进程已经退出、这一页只属于当前进程，那就把 `PTE_W` 加回去，一个字节也不必拷。少了它，shell 每跑完一条命令后第一次写自己的每个页都会白拷一次，恰恰是 COW 想省掉的开销。读取计数与改写 PTE 不是原子的，**也不需要是**：一个页只可能在**本进程被 fork** 时增加引用，而 xv6 的进程是单线程的，此刻不可能发生；并发的退出只能让计数下降，而要释放一页必须经过 0，我们还持有映射，它到不了 0。

**可观测性**

`struct sysinfo` 追加 5 个字段（它没有页大小约束，加字段是安全的；批次 5 的那张字段表只覆盖当时交付的 9 个）：

| 字段 | 来源 |
| --- | --- |
| `pages_shared` | O(1) 计数器：引用计数 ≥ 2 的页数 |
| `pages_shared_ref` | **同一个量的 O(N) 参考实现**，在**同一个** `sysinfo()` 调用里扫一遍状态表 |
| `kref_calls` | `kref()` 累计调用次数（fork 带来的引用总数）|
| `cow_faults` | 被 `cowfault()` 解决的写缺页数 |
| `cow_copies` | 其中真正拷了一页的次数 |

`pages_shared` 与 `pages_shared_ref` 是本项目第三组"O(1) 计数器 vs O(N) 参考实现"（前两组是 `freemem`/`freemem_walk`、`fsinfo`/`fscount_walk`），区别在于这两个数由**同一次系统调用**返回，因而可以互相比较 —— 分成两次调用会引入时间窗。代价是每次 `sysinfo()` 都要在持 `kmem.lock` 时扫 32 KiB 状态表，`neofetch`、`kmemtest`、`cowtest` 和 `priotest` 会承担这个代价。`cow_faults` 与 `cow_copies` 的差值本身即观测量：它统计"因对方已退出而省掉的拷贝次数"。

**自检**

`cowtest` 用已有的观测设施验证四条断言，而不是靠肉眼：

1. **fork 的代价**：先把 32 页读起来，再 fork 一个子进程；子进程报告自己已就绪后**阻塞**在管道上，父进程在"子进程确实活着"的时刻测 `mem_free`。复制式的 fork 会掉 32 页以上，实测应在 16 页以内（页表 + 内核栈 + trapframe）。
2. **写隔离**：子进程写满 32 页后，父进程必须仍读到自己的字节；子进程侧 `cow_copies` 至少增加 32。
3. **copyout 也走 COW**：子进程用 `read()` 把 4 KiB 读进一个与父进程**共享**的页 —— 若 `copyout()` 漏了这条路径，父进程的页会被写脏。
4. **三代共享**：孙进程写满全部页，父与子都必须看到自己的字节。

每一步都断言 `pages_shared == pages_shared_ref`，并在子进程退出后断言共享页数回到基线 —— 引用计数漏减会比内存泄漏更隐蔽。

三个值得写下来的工程决定：

1. **失败路径比成功路径难写**：`uvmcopy()` 中途失败时不能简单回滚。已经 `kref()` 过的页要 `kfree()` 回去，而父进程的 `PTE_W` 只有在该页计数确实回到 `1` 时才能恢复 —— 若它正被更早的一次 fork 共享着，恢复成可写就等于把那个孩子的页也交了出去。
2. **`PTE_COW` 留在单引用的页上是合法状态**：子进程退出后父进程的页仍是"只读 + COW"标记，直到下一次写被 `cowfault()` 的快捷路径修好。这个状态不产生任何拷贝，所以不是代价，但读 PTE 的代码不该假设"只读页一定没有 `PTE_COW`"。
3. **守恒律需要重新对齐口径**：把 `pages_live` 从"`kfree()` 调用次数"改成"真正回链表的次数"不是美化，而是让第二章那套校验继续成立的必要条件；计数器的定义跟着语义走。

##### 批次 11 — 用户身份与权限

路线图阶段三的五个实施批次。它和前面所有批次的性质不同：**这是第一次改动磁盘格式**，而 `fs.img` 是持久状态，改错了不是重新编译能修的；同时它引入的是**安全语义** —— 漏一处检查的症状不是崩溃，而是静默的越权：程序照常运行，只是不该读的读到了。因此每一步都要求配对的负向用例，只测"正向能用"等于没测。

**身份字段与四个系统调用**（`SYS_getuid` = 40、`SYS_getgid` = 41、`SYS_setuid` = 42、`SYS_setgid` = 43）

`struct proc` 增加 `uid`/`gid`；`kfork()` 显式继承、`kexec()` 不重置，所以身份跨 fork/exec 保留。`setuid()`/`setgid()` 只有一条规则：uid 0 可设任意值，其他进程只能"设成自己已有的值"（no-op 形式仍然合法）。**降权单向不可逆** —— 没有 saved-uid，也没有 setuid 位，降权之后回不去。

`setgid()` 单独成一个调用，而不是"组跟随用户"：若 `gid` 恒等于 `uid`，权限模型的 group 一档只会是 owner 档的副本、永远授不出新的权限，等于死代码。两者都要改时，顺序是**先 `setgid` 后 `setuid`**。

**磁盘格式：inode 的属主与权限位**

`struct dinode` 增加 `mode`/`uid`/`gid` 三个 16 位字段。**只加 6 字节不是一个选项**：`mkfs` 有 `assert((BSIZE % sizeof(struct dinode)) == 0)`，而 `IPB = 16` 依赖 `sizeof(dinode) == 64`。所以这 6 字节从 `addrs[]` 里腾出来 —— `NDIRECT` 12 → 10，`sizeof` 仍是 **64**，磁盘布局一个字节都没动（`IPB`、`IBLOCK`、`nmeta` 的推导、`df` 的口径全部继续成立）。代价是单文件上限少 2 KiB（`MAXFILE` 268 → 266，即 266 KiB），由符号自动吸收，测试套件不受影响。

`FSMAGIC` 从 `0x10203040` 升到 `0x10203041`，**并保留旧值**：`fsinit()` 认出旧镜像时会说"这是更早的 inode 格式，请重跑 mkfs"，而不是一句无信息量的 `invalid file system`。**不提供自动迁移** —— 本项目唯一的持久文件系统是每次构建由 `mkfs` 重新生成的 `fs.img`，没有需要跨格式保留的数据；这是一个明确的取舍，不是遗漏。

`mkfs` 把初始文件的属主写 0，mode 由**主机文件名的前导 `_`** 判断（`_cat` → 0755，`README` → 0644），**不读宿主 `stat`** —— WSL 的 drvfs 挂载会把所有文件都报成 0777。

**权限判定只有一份**（`kernel/fs.c` 的 `perm_ok()`）

- 按 owner → group → other 选**唯一**一类，**不回退**：属主命中就只看属主位。若写成"属主不通过再看 group、group 不通过再看 other"，一个被属主设成 `0600` 的文件会被同组或其他人读到 —— 这是静默提权，不是便利。
- **uid 0 绕过读写位，但不绕过执行位**：没有任何 x 位的文件不是程序，`exec` 必须拒绝。这条规则同样用于目录搜索，所以一个 x 位全清的目录对所有人都不可进入（可从父目录 `chmod` 救回）。用同一条规则而不是两条，是刻意的。
- 判据是"**每一位都被授出**"，即 `((mode >> shift) & acc) == acc`。用 `& acc` 的非零值当允许是错的：`O_RDWR` 请求 R|W 时，一个 `0400` 的文件会因为"读那一位命中"而**放行写入**。

**检查点**：`namex()` 穿过每一级目录都要 x；`create()` **只在新条目**时才要父目录的 w（已存在的名字由文件自身的 mode 决定）；`sys_link()`/`sys_unlink()` 要父目录 w；非 root 建立硬链接还必须是属主或对源 inode 同时有读写权限，防止给别人的账户文件等敏感 inode 增加链接；`sys_chdir()` 要目标目录 x；`kexec()` 要执行位；`sys_open()` 按 `omode` 推出需要的位，**`O_TRUNC` 也算一次写**。**权限只在 `open()` 时判定一次**，已打开的描述符不复查 —— 这是 POSIX 行为，也是唯一能避免"检查与使用之间 mode 被改"的做法。

**进程与特权边界**：`kill`、`signal`、`setprio`、`setpgid` 仅允许 root 或同 UID 调用者控制目标，身份读取和操作都在目标进程锁内。非 root 加入已有组或设置终端前台组时，组必须存在且所有当前成员属于自己。`killpg` 对混合身份组只向有权限的成员投递，至少投递一次返回 0，否则返回 -1；终端中断使用保存的前台 UID 再检查成员，不能依赖中断发生时碰巧运行的进程身份。`mknod`、`klog` 和密码输入的 `ttyecho` 仅 root 可用。`psinfo` 保持公开，`ps` 增加 UID/GID 列。

**账户与认证**：`mkfs` 创建三个固定账户、私有主目录和 root 所有的 `/etc/passwd`（0600）。账户数据库是带版本标识的固定长度二进制格式，定义在 `common/auth.h`；与原计划的文本格式不同，不兼容宿主 Unix passwd 文件。口令使用 **PBKDF2-HMAC-SHA256，10,000 轮、16 字节独立盐、32 字节输出**；盐来自构建主机的 `/dev/urandom`，哈希实现用 Python `hashlib` 交叉校验。登录失败不透露用户名是否存在，等待 1/2/4/8 秒（后续固定 8 秒）；账户文件缺失、权限错误或内容无效均拒绝登录。输入上限为 63 字节，超长、空口令和两次输入不一致均拒绝。

`init` 每次启动 `login`，认证后先降 GID、再降 UID，关闭账户文件并清理缓冲区后 exec Shell；没有默认免密 root 通道。测试脚本显式输入教学 root 口令。`passwd NAME` 仅 root 可用，固定长度数据库以一次 write 日志事务原位更新、不先截断，因此崩溃恢复看到旧值或新值。目录锁 `/etc/pwlock` 串行化改密；异常退出遗留锁时由 root 检查后 `rm /etc/pwlock`。每账户盐在改密时保留，因为客户机没有安全随机源。

这是教学认证实现：预置口令公开、工作因子低于生产用途、没有安全随机设备、账户增删、自助改密、setuid 程序、登录会话隔离或密码恢复服务。它验证最小访问控制语义，不声称生产级安全。`whoami` 使用固定账户名映射。

**镜像预算**：`FSSIZE` 为 3200 块（3.125 MiB），元数据 47 块，数据区 3153 块，位图仍只需一块，日志/缓存容量未变。新增认证和权限测试程序后，本地镜像约使用 2049 块（含元数据），剩余约 1151 块；`writebig` 需要 266 个数据块及 1 个间接块。编译器不同会改变镜像使用量，实际以 mkfs/df 和完整回归为准。


##### 功能检查修复 — 2026-10-05

对照 README 和路线图的功能复查发现四项缺陷：前台 Ctrl-Z 后 Shell 等待不返回；父 Shell 中的解析树未释放；语法错误结束整个登录会话；`>>` 覆盖文件开头而非追加。

本次在既有内核和 Shell 上修复：停止通知遵循 wait_lock / p->lock 锁序并防止锁交接期间丢失继续/终止信号；解析分配统一追踪、在失败或 fork 后释放，解析错误返回主循环；新增 O_APPEND，在 inode 锁保护下按写入事务选择 EOF。系统调用号、磁盘格式及预置程序数量保持不变。

新增 `test-shell.py` 并接入 Linux 单核/三核 CI；`sigtest` 增加父进程先等待再停止子进程，`mixstress` 增加独立 fd 并发追加、记录完整性及 dup/大写入检查。现有 `usertests` 和既有断言未放宽。完整验证结果、开发中发现及剩余限制见[功能检查修复日志](#functional-fixes-2026-10-05)。

##### 批次 14 — 宿主工具与符号化

目标是让 `fs.img` 和地址成为宿主可以直接检查、直接操作的对象，同时给后续批次（15 trace、16 check、18 prof）留下共用的底座。本批不改 `kernel/`、`user/`、`mkfs/`，不改磁盘格式，也不新增系统调用和用户程序；新增目录 `tools/`。

**交付**

| 文件 | 内容 |
| --- | --- |
| `tools/onyxfs.py` | `ls` / `cat` / `stat` / `fsck` / `put`，`--json` |
| `tools/symbolize.py` | `0x...`、`文件:地址`、stdin → `<prefix>addr2line -f -C -e <elf>` |
| `test-tools.py` | `unittest`：布局推导、坏 magic/旧 magic、截断、脏日志、位图泄漏、inode 越界、`size` 范围内缺失的直接块/间接块/间接项、`put` 复用含旧数据的空闲块、`put` 前后一致性与文件模式、头解析失败、符号化；`--qemu` 追加一次客户机回读 |

**布局常量不硬编码**

块大小、直接块数、目录项名长、`FSMAGIC`、`LOGBLOCKS`、`FSSIZE`、`NINODES` 都在每次运行时从 `kernel/fs.h`、`kernel/types.h`、`kernel/param.h`、`mkfs/mkfs.c` 解析；`NINDIRECT`、`MAXFILE`、`IPB`、`BPB` 按头文件里的同一公式重新计算。`struct dinode`、`struct dirent`、`struct superblock` 的字段偏移也由解析出的字段类型按 C 对齐规则推出，所以 `mode`/`uid`/`gid` 这类后来追加的字段不需要在 Python 里再写一遍。缺宏、未知类型、结构体大小与 mkfs 的假设不符时直接报错并指出文件名与名字，不退回默认值；`test-tools.py` 通过复制头文件并删掉 `#define BSIZE` / 改名 `struct dinode` 来验证这一点（退出码 2，不是 1）。

**`fsck` 的判据**

`fsck` 以"干净镜像"为标准，退出码 0 表示无错误：

1. superblock：magic（旧格式给出专门的提示）、`size`/`nblocks`/`nlog`/`logstart`/`inodestart`/`bmapstart` 与头文件推导值一致、文件长度足够、`ninodes` 与 `mkfs` 的 `NINODES` 一致；
2. 日志：头部的 `n` 必须在 `[0, nlog)`，非 0 表示有未提交事务，按错误报出（宿主不重放日志）；
3. 位图：元数据块必须占用、镜像末尾之后的位必须为 0、被 inode 引用的块必须在数据区内且已标记；
4. inode：类型合法、`nlink ≥ 1`、大小不超过 `MAXFILE * BSIZE`、设备节点大小为 0、目录大小是目录项大小的整数倍；
5. 地址：直接块与间接块都要落在数据区并被位图标记，同一块被两处引用报"已被谁使用"；`size` 范围内的直接块、间接块或间接表项缺失一律报错（文件系统没有稀疏文件语义）；
6. 目录：从根遍历，`. ` 与 `..` 的位置和指向、重名、空名、带 `/` 的名字、指向空闲 inode 的项、同一目录被两个父目录引用；
7. `nlink`：目录按 `1 + 子目录数`、普通文件按目录项引用数核对；分配了却不可达的 inode 单独报出；
8. 泄漏：位图标为占用但没有任何 inode 引用的数据块逐个报出。

所有信息都带 inode 号、块号或路径，测试据此断言"指出具体 inode/块"。

**`put` 的安全边界**

`put` 先跑一次 `fsck`，不干净直接拒绝；然后**在内存里**分配 inode 与数据块、写间接块、往根目录找空槽或扩展目录、置位图，再对重建后的 bytearray 完整跑一次 `fsck`，只有仍然干净才落盘。落盘用同目录临时文件 + `fsync` + `os.replace`，并保留原镜像的文件模式（`mkstemp` 默认 0600），失败时删掉临时文件、原镜像不动。因此"拒绝"和"失败"都不会留下半写状态，`test-tools.py` 用逐字节 hash 断言这一点。

限制是刻意的：只写根目录、只加普通文件、不覆盖同名文件、不支持目录/设备/硬链接；模式固定 `0644`、属主 `uid 0`；单文件不超过 `MAXFILE * BSIZE`，名字不超过 `DIRSIZ` 字节。运行中的 QEMU 持有旧 inode，所以替换后客户的写入落在旧镜像上，约定先退出 QEMU 再 `put`。

**`symbolize.py`**

前缀按 `--toolprefix`、`TOOLPREFIX`、`riscv64-elf-`、`riscv64-linux-gnu-`、`riscv64-unknown-elf-`、`riscv64-none-elf-`、`riscv64-unknown-linux-gnu-` 依次探测，同一脚本在 macOS、WSL2 与 Linux CI 上通用。`NAME:地址` 里的 `NAME` 先按路径，再按 `user/_NAME` 解析；内核默认 `kernel/kernel`。找不到 `addr2line` 时列出所有尝试过的名字并提示 `--toolprefix`，退出码 2；地址没有符号时打印 `??` 并以退出码 1 结束，不会静默返回空。

**验收结果**

本机（WSL2 / Ubuntu 26.04 / Python 3.12.16 / QEMU 10.2.1 / riscv64-linux-gnu-gcc 15.2.0）：

| 命令 | 结果 |
| --- | --- |
| `make fmt && git diff --exit-code` | 无差异（本批不涉及 C 源文件） |
| `make mkfs/mkfs kernel/kernel fs.img` | 通过，3200 块 / 47 元数据块 |
| `python3 tests/test-harness.py` | 21 项通过 |
| `python3 tests/test-auth.py` | 1 项通过 |
| `python3 tests/test-tools.py` | 33 项通过，约 6.2 秒 |
| `python3 tests/test-tools.py --qemu` | 34 项通过，约 7.3 秒（含一次客户机启动与 `cat` 回读） |
| `python3 tools/onyxfs.py fsck fs.img` | 退出码 0，`clean` |
| `python3 tools/symbolize.py --kernel 0x80000af2` | `panic at ./kernel/printk.c:231` |
| `python3 tests/test-shell.py --cpus 1` | syntax / memory / append / jobs 全部 PASS |

未执行：三核 QEMU 回归与 Linux CI。本批不涉及内核、页表、信号与磁盘格式，按计划 §2.5 只要求宿主测试、构建和一次 QEMU 冒烟；合并前仍以 PR 的 Linux 单核/三核 CI 为准。

##### 批次 15 — 系统调用飞行记录器

目标是让一次失败能回答“谁、在什么时候、调用了什么、参数和路径是什么、返回什么”，并在 panic 时保留现场。默认路径不变：没有进程开启 trace 时，每个系统调用只多一次标志分支，不写环、不复制路径。

**交付**

| 文件 | 内容 |
| --- | --- |
| `kernel/trace.h` | 共享的 `struct trace_entry`、`TRACE_*` 常量、系统调用名表 `TRACE_SYSCALLS(X)` |
| `kernel/trace.c` | 1,024 条记录的全局环、入口/返回记录、`tracectl` / `traceread`、panic 转储 |
| `kernel/syscall.c` | 在入口与返回处记录，路径类调用在入口有界复制路径 |
| `kernel/proc.[ch]` | 进程增加 `trace` 标志；`allocproc` 清零，`fork` 继承，`exec` 保留 |
| `kernel/syscall.h`、`defs.h`、`sysproc.c`、`user/usys.pl`、`user/user.h` | 登记 `SYS_tracectl = 49`、`SYS_traceread = 50` 及用户桩 |
| `user/trace.c` | `trace` 命令：`-f`、`-p PID`、`-e call,...`、`-o file` |
| `user/tracetest.c` | `DEDICATED` 自检：失败调用、ppid、按 pid 附着、关闭、权限与过滤、回绕、并发写者、并发 CLEAR、双目标隔离 |

**记录与环**

`struct trace_entry` 为 96 字节（`tick`、`ret`、`args[3]`、`pid`、`ppid`、`uid`、`syscall`、`mode`、`flags`、`seq`、`path[32]`），环共 96 KiB 静态内存。记录点只在 `syscall()`：入口写 ENTER、参数与路径，返回写 EXIT 与返回值；进程在本次调用中关闭 trace 时，只留入口、不写出口。

写者由 `trace_lock` 串行化：每个记录在持锁期间领取唯一索引、把槽位的 `seq` 置 0、填完记录后以 release 写入最终序号，再以 release 前移写索引，因此两个 hart 不会写到同一个槽位，较晚完成的旧写者也不能把索引改回去。普通读取逐槽加锁复制，释放锁后校验窗口期望序号，再按 UID 过滤并复制到用户态。panic 转储保持无锁，复制前后校验序号。已被覆盖的窗口槽位直接跳过。路径保留前 31 字节，定长字段的剩余字节清零。环回绕时新记录覆盖旧记录，`traceread` 通过 `lost` 返回自上次 `TRACE_CLEAR` 以来被覆盖的记录总数（单调增加），并在 `trace` 命令中按增量提示。

路径类调用（`open`、`mknod`、`unlink`、`link`、`mkdir`、`chdir`、`exec`、`chmod`、`chown`）在入口用最多 31 字节的 `fetchstr` 复制路径；复制失败就把路径清空，不影响系统调用本身。EXIT 记录复用栈上已复制的路径，不再第二次读取用户内存，因此 `exec` 成功后也能显示被执行的路径。

**权限与读取**

- `tracectl(op, pid)`：`op` 为 `TRACE_ON` / `TRACE_OFF` / `TRACE_CLEAR`；`pid = 0` 表示调用者自己。控制另一个进程的规则与 `signal()` 一致：root 或同 UID；`TRACE_CLEAR` 仅 root，并在 `trace_lock` 下清零索引与全部 `seq`，已进入 `trace_record()` 的写者会先完成，因此清空后不会再有旧索引的记录被发布。
- `traceread(buf, max, lost)`：返回最近的至多 `max` 条记录（最旧到最新），不带游标；调用者用记录中的 `seq` 去重和续读。非 root 调用者只会收到 `uid` 等于自己的记录，其他 UID 的记录在内核里过滤掉，不进入用户缓冲区。任何锁都不跨 `copyout`。
- 与计划文字的差异：计划写“非 root 读取其他 UID 的环返回 -1”。实现选择“过滤后不可见，只有自己的记录时返回 0”。理由是返回 -1 会让非 root 的 trace 结果取决于 root 是否恰好也在 trace，而真正的安全属性是不泄露；跨 UID 的 `tracectl` 仍然返回 -1，`tracetest` 同时验证这两点。
- 另一个差异是 `-f`：`fork` 继承 `trace` 标志是内核规则，子进程和孙进程总会被记录，所以 `-f` 只是把这一行为写清楚，不改变行为；`trace` 命令只对被跟踪目标开启标志，自身的轮询循环不被记录。

**panic 转储**

`panic()` 打印原因后，如果当前进程的 `trace` 为真，从环中取该 pid 的最后 32 条记录按时间顺序打印。路径只读环、不加锁、不分配内存；环回绕或遇到正在改写的槽位时在末尾打印 `trace: partial`。因为会停机，这项能力用临时构建（在 trace 的 `open` 入口插入一次 `panic("trace test")`）验证，验证后立即还原，不加入常规回归。实际输出：

```
panic: trace test
trace: last 1 records for pid 4
trace: 4 3 enter open("/no/such/file",0,1ac8)
```

**`trace` 命令**

输出固定为 `pid ppid name(args) = ret`；路径类调用的第一个参数显示为带引号的路径，其余参数以十六进制显示，返回值按十进制显示。`-e` 只过滤显示（记录仍在环里），`-o` 写入文件而不是控制台，`-p PID` 附着到已存在的进程并持续跟踪它及其后代。命令模式在子进程 `exec` 前开启标志，父进程每 tick 排空一次环，通过成功的 `fork` 返回值登记子 PID，即使子进程被重新收养也能继续追踪。所有已识别目标退出后，最后排空一次环，复查新发现的后代，并返回直接目标的退出码。

排空时命令只打印目标及其后代：目标 pid 在启动时加入集合，之后按记录顺序检查 `ppid`，父进程已知的记录把它的 `pid` 也加入集合。因此同一台机器上并行运行的多个 `trace` 不会互相混入输出，root 也不会把其他 UID 的追踪记录写进某个目标的结果；集合最多保存 1,024 个 pid。`-f` 只说明这一继承行为。

**验收结果**

本机（WSL2 Ubuntu 26.04 / Python 3.12.16 / QEMU 10.2.1 / riscv64-linux-gnu-gcc 15.2.0 / clang-format 21.1.8，QEMU 走 TCG）：

| 命令 | 结果 |
| --- | --- |
| `make fmt && git diff --exit-code` | 无差异 |
| `make kernel/kernel fs.img` | 通过，3200 块 / 47 元数据块 |
| `python3 tests/test-harness.py` | 21 项通过 |
| `python3 tests/test-auth.py` | 1 项通过 |
| `python3 tests/test-xv6.py dedicated --cpus 3` | 13 项全部 PASS，`fslimit` 48.9 s，`tracetest` 22.6 s |
| `python3 tests/test-xv6.py dedicated --cpus 1` | 13 项全部 PASS，`fslimit` 45.8 s，`tracetest` 20.9 s |
| `python3 tests/test-xv6.py usertests --cpus 3` | `ALL TESTS PASSED`，197.9 s |
| `python3 tests/test-xv6.py usertests --cpus 1` | `ALL TESTS PASSED`，181.6 s |
| `python3 tests/test-xv6.py crash --cpus 3` | PASS，7.7 s |
| `python3 tests/test-xv6.py crash --cpus 1` | PASS，7.3 s |
| `python3 tests/test-stage3.py --cpus 1` / `--cpus 3` | 两项均 PASS |
| `python3 tests/test-shell.py --cpus 1` / `--cpus 3` | syntax / memory / append / jobs 全部 PASS |
| 临时 panic 构建 + 手工启动 | 转储出 pid/ppid、`open` 路径与参数；还原后重新构建通过 |

手工 `/trace -e open /ls /` 能看到 `open("//etc",0x0,0xE) = 4` 这类带路径的记录；`/ls` 的逐字符写和目录读会产生上千条记录，环回绕时输出 `[trace: 724 older records lost]`，符合“诊断流不是可靠审计日志”的定位。

新增用例的有效性单独验证过：临时把 `trace_record()` 还原成无锁的 load/store 后，三核 `tracetest` 在“并发写者发布每条记录”处失败；临时去掉 `trace` 命令的后代过滤后，在“第一个输出不包含另一个目标”处失败。两处随后均还原。

未执行：Linux CI 与 macOS 构建（本机为 WSL2）；合并前仍以 PR 的 Linux 单核/三核 CI 为准。

**限制**

- 环是固定 96 KiB 静态内存。目标程序的写/读很密集时会很快覆盖旧记录；记录丢失以 `lost` 和 `[trace: ... lost]` 明示，不保证完整。
- `TRACE_CLEAR` 会让并发 `traceread` 的 `seq` 游标失效：清空后序号从 1 重新开始，正在运行的 `trace` 命令需要重启。写者本身不再与 CLEAR 竞态。
- `ppid` 在记录时未持有 `wait_lock`，并发被收养时可能显示新的父进程；这与 trace 的 best-effort 定位一致。
- `trace` 命令轮询周期为一个 tick，目标在两次轮询之间产生超过 1,024 条记录时会丢记录；`-o` 也只写实际读到的部分。
- `trace -p` 会等待目标及已识别的后代退出，不能中途停止；需要提前结束时由目标自身退出或从另一个终端杀掉目标。
- 不把 trace 当作安全审计或持久化日志：环会覆盖，panic 输出允许不完整，非 root 只能看到自己的记录。

##### 批次 16 — 内核不变式检查

目标是把“测试没打印 FAIL”提升为“内核自己的账目和引用关系没有被破坏”。`check` 不修复任何东西，只做一次只读扫描；默认启动路径、系统调用编号顺序和磁盘格式都不变，新增的只有一个 root-only 系统调用和一个用户程序。

**交付**

| 文件 | 内容 |
| --- | --- |
| `kernel/check.c` | 进程表 / VMA / fd / inode 与目录 / 位图 / 日志头 / 页分配器的只读扫描，4 KiB 固定报告缓冲 |
| `kernel/sysproc.c`、`kernel/syscall.h`、`kernel/syscall.c`、`kernel/defs.h` | `SYS_kcheck`（51）与内核入口 `kcheck()` |
| `kernel/fs.c`、`kernel/kalloc.c`、`kernel/log.c`、`kernel/file.c` | 快照函数 `fscount_get()`、`kmem_snapshot()`、`log_check()`、`file_snapshot()` |
| `kernel/param.h`、`mkfs/mkfs.c` | `NINODES` 移到 `param.h`，mkfs 与内核共用同一处常量 |
| `user/check.c` | `check` 命令：打印报告；`--stats` 只打印 `stats:` 与 `violations=` 两行；有违规时退出码 1 |
| `user/user.h`、`user/usys.pl`、`Makefile`、`user/help.c` | 用户桩、`UPROGS` 与帮助索引登记 |
| `test-xv6.py` | `check` 加入 `DEDICATED`；新增 `--check`，在每个专用用例成功后于同一会话执行 `testrun check --stats` |
| `test-tools.py` | `--qemu` 下新增两个坏镜像用例：改 `README` 的 `nlink`、清掉超级块在位图中的位 |

**检查项与判据**

| 类别 | 判据 |
| --- | --- |
| 进程 | `state` 在 `UNUSED..ZOMBIE` 内；非 `UNUSED` 的 `pid > 0`；同一 pid 不重复；`parent` 为空或落在 `proc[]` 内 |
| VMA | 已用槽位 `start < end`、页对齐、落在 `[MMAPBASE, MMAPEND)`；`prot` 为 `READ` 或 `READ|WRITE`；`offset` 页对齐；匿名映射 `offset == 0`；文件映射的 `file->ref > 0`；两两不重叠 |
| fd | 槽位指针属于 `ftable`；`ref > 0`；`type` 在 `FD_PIPE..FD_DEVICE` 内 |
| inode | `type` 为 `T_DIR`/`T_FILE`/`T_DEVICE`；`size <= MAXFILE*BSIZE`；直接块、间接块与间接块内的地址都落在数据区 `[nmeta, size)`；目录必须有 `.`（指向自己）和 `..`；`..` 必须等于目录项所在的那个父目录 |
| nlink | 普通文件：`nlink` 等于所有命名的目录项数量；目录：`nlink` 等于 `1 + 子目录数`（与 mkfs/mkdir 的记账方式一致） |
| 文件系统 | 位图块数与 `fs_nused_blocks`、inode 数与 `fs_nused_inodes` 对照；`size`/`nlog`/`logstart`/`inodestart`/`bmapstart` 与 `FSSIZE`、`LOGBLOCKS`、`NINODES` 自洽；**元数据块必须标为已分配** |
| 分配器 | `kmem.nfree` 等于实际遍历到的空闲页数；`nfree + live + 内核映像页 == NPAGE` |
| 日志 | 内存中的日志头长度在 `0..LOGBLOCKS` 内，目的块号都在镜像范围内 |

`nlink == 0` 的孤儿按计划只列出、不计违规。目录的 `nlink` 规则与 `onyxfs.py fsck` 保持一致：目录自身只由 `.` 计一次，每个子目录的 `..` 再加一次，目录自己的 `..` 不会给父目录多加一次。

**并发与语义**

- `wait_lock` 只在进程表快照期间持有，`p->lock` 一次只持有一个，读完 `state/pid/parent/vmas/ofile` 就释放。
- 完全不持 inode 锁：目录内容用 `bread()` 按块读原始数据。这样即使某个 inode 的 `nlink` 在这期间降到 0，也不会经由 `iput()` 触发 `itrunc()`——检查器修改状态就等于销毁证据。
- 不持任何锁跨 `copyout`；报告先写进静态缓冲区，最后一次性拷出。
- 同一时刻只允许一个扫描：`busy` 用原子交换置位，第二个调用直接返回 -1，而不是等锁或覆盖第一份报告。
- 违规继续扫描、最多记录 16 条，其余只计数；孤儿最多列 8 条，两者都由 `stats:` 行给出总数。

**与计划的差异**

1. 系统调用与用户态桩命名为 `kcheck`，命令仍是 `check`。仓库里 `cowtest`、`idtest`、`mixstress`、`mmaptest`、`priotest`、`privtest` 各自定义了全局 `check()` 辅助函数，直接用同名会同时撞上 `usys.S` 的桩和编译期声明；重命名 245 处测试调用不值得，接口本身没有变化。
2. 计划写“按 inode 号顺序逐个加锁”，实现改成完全不加 inode 锁、只读原始块。理由同上：加锁读取孤儿 inode 会让 `iput()` 走截断路径。
3. 计划要求“位图与 `fs_nused_blocks`/`fs_nused_inodes` 一致”。这两组计数在启动时由 `fscount_scan()` 按位图和 inode 表重新校准，运行中天然一致，单靠对比查不出问题；因此额外加入“元数据块必须已分配”的布局判据，并把验收第 4 条的“位图计数不符”具体化为“清掉元数据位后必须报出”。块泄漏仍由宿主 `onyxfs.py fsck` 负责。
4. 页数守恒加入了内核映像页：`NPAGE` 覆盖全部 RAM，而 `kinit()` 只释放 `end` 之后的内存，映像自身占用的页既不在空闲链表也不在 `live` 里。

**验收结果**

本机（WSL2 / Ubuntu 26.04 / QEMU 10.2.1 / riscv64-linux-gnu-gcc 15.2.0 / Python 3.12.16）：

| 命令 | 结果 |
| --- | --- |
| `make fmt && git diff --exit-code`（提交后） | 无差异 |
| `make kernel/kernel fs.img` | 通过，3200 块 / 47 元数据块；镜像用到 2434 块，余 766 块 |
| `python3 tests/test-harness.py` / `test-auth.py` | 21 项 / 1 项通过 |
| `python3 tests/test-tools.py` | 30 项通过 |
| `python3 tests/test-tools.py --qemu` | 33 项通过；坏 nlink 镜像报 `violation: inode 2: nlink 2 but 1 directory entries name it`，坏位图镜像报 `violation: metadata block 1 is marked free in the bitmap`，两者退出码均为 1 |
| `python3 tests/test-xv6.py dedicated --cpus 1` | 14 项全部 PASS，`check` 1.492 s，`fslimit` 48.165 s，`tracetest` 21.775 s |
| `python3 tests/test-xv6.py dedicated --cpus 3` | 14 项全部 PASS，`check` 1.599 s，`fslimit` 56.532 s，`tracetest` 22.763 s |
| `python3 tests/test-xv6.py usertests --cpus 1` / `--cpus 3` | `ALL TESTS PASSED`，197.824 s / 199.933 s |
| `python3 tests/test-xv6.py crash --cpus 1` / `--cpus 3` | PASS，7.362 s / 7.68 s |
| `python3 tests/test-stage3.py --cpus 1` / `--cpus 3` | 均 PASS |
| `python3 tests/test-shell.py --cpus 1` / `--cpus 3` | syntax / memory / append / jobs 全部 PASS |
| 同会话 `check --stats` → `fslimit 650` → `mixstress` → `cowtest` → `check --stats` | 前后完全一致：`fd=12 vma=0 inode_used=56 blocks_used=2434 inodes_used=56`，`violations=0` |
| 单次扫描耗时（宿主侧连续 6 次计时） | 每次约 0.08 s（含命令回显与轮询，轮询间隔 20 ms） |
| `fslimit --check`（同一会话末尾追加检查） | PASS |

新增用例的有效性单独验证过：改掉 `README` 的 `nlink` 后 `check` 精确报出该 inode；清掉超级块位图位后报出元数据块；两者都在 QEMU 中实测，随后恢复镜像。`violations` 计数与退出码由 `testrun` 换算，宿主不需要解析文本才能判断成败。

未执行：Linux CI 与 macOS 构建（本机为 WSL2）；合并前仍以 PR 的 Linux 单核/三核 CI 为准。

**限制**

- 报告是 best-effort 快照：扫描期间其他进程可以改变状态，单条违规可能是竞态而不是 bug。只在空闲/单用例环境下断言 `violations=0`。
- 同一时刻只允许一个扫描；并发调用返回 -1，不排队等待。
- inode/目录扫描是 O(inode 数 + 目录项数)，计数表按 `NINODES` 静态分配。若提高 `NINODES`，这份静态内存和扫描时间都会增长。
- 不审计页表叶子与 `page_state` 的逐页引用关系（计划中的 16.2），也不检查块泄漏；前者成本高且需要跨核处理，后者仍由 `onyxfs.py fsck` 负责。
- 读不了目录的镜像仍可能在读取阶段 panic（与计划第 5 条一致）；`check` 不承诺救回无法读取的镜像。
- 不修复任何东西：修复仍走正常文件操作或 `mkfs`。

##### 批次 17 — DevLink：宿主与客户机的控制通道

目标不是“多一个命令”，而是同一个 QEMU 会话内改程序、传程序、跑程序，不重启、不重建镜像。默认启动路径保持不变：只有 `make dev` 会把第二个 virtio-mmio 槽接到宿主 socket，普通 `make qemu` 不加载任何 DevLink 设备。

**交付**

| 文件 | 内容 |
| --- | --- |
| `kernel/virtio_console.c` | 槽 1 的 virtio-serial 驱动：RX/TX 两个队列、128 KiB 接收 FIFO、同步发送、`AGENT` 字符设备 |
| `kernel/memlayout.h`、`kernel/vm.c`、`kernel/plic.c`、`kernel/trap.c` | `VIRTIO1 = 0x10002000`、IRQ 2、内核页表映射与中断分发 |
| `kernel/file.h` | `AGENT` 主设备号 2 |
| `user/agent.c` | 帧协议、`ping`/`exec`/`put`/`get`/`stat`/`klog`、分片与重同步 |
| `user/init.c` | 启动时创建 `/dev`、`/dev/agent`，`chmod 0600`，fork/exec `agent` |
| `Makefile` | `make dev`（`DEVSOCKET`，默认 `~/.onyx-dev/dev.sock`）、`make dev-reload`、`devlink-test`、`UPROGS`/`OBJS` |
| `tools/onyxctl.py` | 仅标准库的宿主客户端与 CLI，含 `watch` 热重载 |
| `test-devlink.py` | 端到端测试：自己启动 `make dev`，临时 socket，结束时杀掉整个进程组 |
| `.github/workflows/test.yml` | 单核/三核 Linux job 增加 `python3 tests/test-devlink.py` |
| README、USER_GUIDE、help | 命令、开发接口边界与限制 |

**协议**

12 字节帧头，小端：

| 字段 | 长度 | 说明 |
| --- | --- | --- |
| magic | 4 | `"ONYX"`（0x58594e4f） |
| type | 1 | 1 ping、2 exec、3 put、4 get、5 stat、6 klog；响应置 0x80 |
| flags | 1 | bit 0 表示同一请求还有后续帧 |
| length | 2 | 本帧负载长度，单帧上限 4000 |
| id | 4 | 请求编号，响应原样带回 |

单次请求/响应上限 64 KiB，两个方向都支持分片。`exec` 的负载是 `argc` 加逐个长度前缀的参数；`put` 是路径、模式和文件内容；`get`/`stat` 只带路径；`klog` 带 seq 游标。`exec` 先按原样 `exec`，失败后再试 `/<name>`，与 Shell 的命令查找保持一致；引号、管道和变量展开由调用者自己拆分。

`exec` 的实现按计划的第一版：子进程把 stdout/stderr 重定向到 `/dev/ag-output/stdout 和 /dev/ag-output/stderr`，退出后回传并删除，单路输出上限 32 KiB。没有做流式输出。

**关键取舍与计划文字的差异**

1. **`virtserialport` 换成 `virtconsole`**。QEMU 把 virtio-serial 的 0 号端口保留给 `virtconsole`：不带 `nr` 的 `virtserialport` 会拿到 1 号端口，数据进入队列 4，而 `guest_connected` 在非 multiport 模式下只会在 0 号端口上置位——结果是宿主的数据被静默丢弃。`nr=0` 会被 QEMU 直接拒绝（"reserved for virtconsole devices"）。因此 `make dev` 用 `-device virtconsole,chardev=devlink,name=agent`，端口 0、队列 0/1，刚好是计划想要的“单端口、不启用 multiport”。
2. 不协商 `VIRTIO_CONSOLE_F_MULTIPORT`、`F_SIZE`、`F_EMERG_WRITE`，只接受 `VIRTIO_F_VERSION_1`（若设备提供）。没有控制队列。
3. **接收 FIFO 定为 128 KiB，而不是几 KiB**。virtio-serial 没有流控：QEMU 只要还有已投递的描述符就继续写，FIFO 满后只能丢字节，而丢字节会让帧失步。单次请求上限 64 KiB，128 KiB 留出一倍余量；这个大小是协议契约的一部分，不是可随手调小的参数。
4. **agent 在失步时重同步而不是退出**：宿主超时重试会重连并重发，客户机可能正停在旧帧的负载中间；按字节滑动直到帧头 magic 匹配，最多浪费一次请求，不会把整个调试通道打死。
5. **宿主侧的失败诊断**：每个请求都有超时和独立 id；只读请求可在重连后用新 id 重发，exec 和 put 只发送一次。超时或断链时错误信息包含请求 id、尝试次数、帧内已收字节数和响应体已收字节数，便于区分“agent 没起来”“帧被截断”和“传到一半断链”。`klog` 支持 `--cursor-file` 与 `--follow`，游标按返回的 seq 写回文件，跨调用增量拉取；`put -` 从 stdin 读，`get -` 写 stdout；`watch` 可监视目录或单个 `.c` 文件。
6. 没有新增系统调用：`exec`/文件操作复用既有调用，`klog` 复用 `klog()`，权限仍由 `/dev/agent` 的 0600 节点和既有文件权限检查决定。
6. `check` 这一类“检查器”不修改状态的原则同样适用：驱动只在初始化和收发路径写设备寄存器与自己的队列，不碰文件系统。

**验收结果**

本机（WSL2 / Ubuntu 26.04 / QEMU 10.2.1 / gcc 15.2.0）：

| 命令 | 结果 |
| --- | --- |
| `make dev` 启动 | 探针打印 `devlink: virtio-serial ready, rxq=8 txq=8 descriptors=8, features=0:30000006` |
| `make qemu` 普通启动 | 无 devlink 输出；`ps` 中没有 `agent`；`cat /dev/agent` 返回读错误，登录与既有流程不变 |
| `python3 tests/test-devlink.py` | 6 项全部 PASS：ping protocol=1、exec `testrun cowtest` 退出码 0、9000 字节 put/get SHA-256 一致、`/dev/agent` 模式 0600、热重载 516 ms、失败命令保留 127 |
| `make dev-reload` / `onyxctl watch` 手工验证 | 保存 `user/echo.c` 后 532 ms 内打印新程序输出，QEMU 不重启、`fs.img` 不重建 |
| `make kernel/kernel fs.img` | 通过；镜像 2471/3200 块，余 682 块 |
| `test-harness.py` / `test-auth.py` / `test-tools.py` | 21 / 1 / 30 项通过 |
| `test-xv6.py dedicated --cpus 1` / `3` | 13 项全部 PASS，`fslimit` 50.79 s / 55.96 s，`tracetest` 23.19 s / 22.99 s |
| `test-xv6.py usertests --cpus 1` / `3` | `ALL TESTS PASSED`，206.19 s / 213.08 s |
| `test-xv6.py crash --cpus 1` / `3` | PASS，9.49 s / 8.66 s |
| `test-stage3.py`、`test-shell.py` 单核/三核 | 全部 PASS |

`test-devlink.py` 自带 `make dev`：临时 socket、独立进程组，结束时先 SIGTERM 再按需 SIGKILL，并断言 QEMU 进程确实退出；串口输出写入 `test-results/`，失败时打印最后 25 行。

未执行：Linux CI 与 macOS 构建（本机为 WSL2），合并前以 PR 的 Linux 单核/三核 CI 为准。

**限制**

- 这是本机开发接口：没有认证，不做网络监听；安全边界是“宿主本地 socket + root 客户机进程”。不要转发或暴露给不可信用户。
- `/dev/agent` 只有 root 可读写；agent 串行处理请求，一次只有一个宿主连接。同时打开第二个读端会失败。
- 单次请求/响应上限 64 KiB，`exec` 单路输出上限 32 KiB；超过上限的文件传输和输出会被拒绝或截断（`get` 拒绝，`exec` 截断）。
- 接收 FIFO 满时丢弃字节并计数；协议失步后 agent 会重同步，但这次请求会失败。
- 不使用 multiport，因此只有一个端口；`dev` 设备只在 `make dev` 下存在。
- `exec` 依赖客户机 `/dev/ag-output` 可写（agent 启动时创建）；磁盘满时 exec 会以 127 或 126 失败并返回 stderr。
- 热重载监视的是 `user/*.c` 的修改时间；`watch` 串行执行，保存后需要等当前这次运行结束才会处理下一次修改。

##### 批次 20.2 — `sleep` 与不带 `/` 的命令查找

目标是让 Shell 换到别的目录后仍能直接执行命令，并提供一个不依赖 RTC 的等待手段。本批**不新增系统调用**、不改磁盘格式、不改 `exec` ABI。

**交付**

| 文件 | 内容 |
| --- | --- |
| `user/sleep.c` | 校验整数秒数并按 tick 等待。到期返回 0，参数错误返回 2，前台 Ctrl-C 触发内核默认退出码 130 |
| `user/sh.c` | `EXEC` 分支：不含 `/` 的名字先按原样 `exec`，失败后再试 `/<name>`；补 `#include "kernel/param.h"` 取 `MAXPATH` |
| `user/help.c` | `system` 组新增 `sleep` 条目 |
| `Makefile` | `UPROGS` 增加 `$U/_sleep` |
| `README.md`、`USER_GUIDE.md` | 更新程序计数、命令查找规则和 `sleep` 的用法 |

**设计取舍**

1. **复用既有的计时接口。** `pause(ticks)` 等待时钟 tick，遇到待处理信号可提前返回。作业由 `fg` 或 `bg` 恢复时，`sleep` 根据 `uptime()` 计算已过去的 tick，仅等待剩余时间。若在暂停期间已经到期，恢复后立即完成。
2. **每秒按 10 tick 换算。** QEMU 中一个 tick 约 100 ms。命令接受 1 至 86400 个整数秒。作为对[开发环境能力计划](#batch14-dev-experience-plan) §11.3 的零秒特例，`sleep 0` 立即返回。
3. **不用 `atoi`。** `atoi("12abc")` 返回 12、`atoi("abc")` 返回 0，都会把输入错误变成一次错误时长的睡眠；解析器逐字符校验并检查溢出，失败返回 2。
4. **命令查找先原样、再 `/name`。** 含 `/` 的显式路径不回落，`./ls` 与 `/ls` 语义不变；不引入 `PATH`，避免与 20.3 的 `exec` 改动叠加。
5. **终止信号沿用内核默认行为。** 在前台按 Ctrl-C 发送 `SIGINT`，内核以状态码 130 终止进程。
6. **命令查找沿用现有的失败状态。** Shell 子进程在两次 `exec` 都失败后打印错误并执行 `exit(0)`。命令退出状态留给后续批次处理。

**初版验收结果**

以下是作业恢复修复前的记录。环境为 WSL2、QEMU 10.2.1、riscv64-linux-gnu-gcc 15.2.0、Python 3.14.4、clang-format 21.1.8。

| 命令 | 结果 |
| --- | --- |
| `make fmt && git diff --exit-code` | 通过（首次 `make fmt` 修正 `MAX_SECONDS` 的宏对齐一处） |
| `make kernel/kernel fs.img` | 通过，`nmeta 47`、`balloc: first 2565`、3200 块，镜像含 `user/_sleep` |
| `python3 tests/test-harness.py` | 21 项通过 |
| `python3 tests/test-auth.py` | 1 项通过 |
| `python3 tests/test-tools.py` | 35 项通过（8.3 s） |
| `python3 tests/test-tools.py --qemu` | 38 项通过（11.9 s，含一次客户机启动与 `put` 写回读） |
| `python3 tests/test-stage3.py` | 2/2 通过（`test_login`、`test_invalid_images`），CPU=3 |
| `python3 tests/test-shell.py` | 4/4 通过（syntax / memory / append / jobs），CPU=3 |
| `./tests/test-xv6.py dedicated --cpus 3` | 14 项全部 PASS：`check` 1.4 s、`cowtest` 1.5 s、`kmemtest` 1.4 s、`waitxtest` 1.8 s、`cputest` 5.3 s、`priotest` 7.3 s、`idtest` 1.3 s、`permtest` 3.7 s、`privtest` 2.4 s、`mmaptest` 5.8 s、`mixstress` 8.2 s、`sigtest` 2.6 s、`fslimit` 64.6 s、`tracetest` 26.9 s |
| `./tests/test-xv6.py usertests --cpus 3` | `ALL TESTS PASSED`，251.5 s |
| `./tests/test-xv6.py crash --cpus 1` / `--cpus 3` | PASS，6.8 s / 7.2 s |
| 手工验证 | `sleep 0/1/5`、`sleep`（usage，退出码 2）、`sleep abc`/`-1`/`1.5`/`999999999`（拒绝）、`cd /etc` 后 `ls` 可用、`./ls` 失败、`/ls` 可用、`sleep 5` 中 Ctrl-C 终止 |
| `df` | 2568/3200 块已用、62/200 inode 已用；比加 `sleep` 前多 42 块、1 个 inode |

未执行：`CPUS=1` 的 `dedicated` 与 `usertests`（本地只跑三核，以 PR 的 Linux 单核 CI 为准）。

**评审修复验证**

macOS arm64 的 QEMU 单核、三核均通过全部 6 项 Shell 测试。新增的 `lookup` 用例验证当前目录优先、根目录回落和显式路径。`sleep` 用例核对参数退出码、1 秒对应 10 tick，以及等待中的作业收到 `SIGCONT` 后继续运行。将路径缓冲区移出递归栈后，RISC-V GCC 16.2 生成的 `runcmd` 栈帧由 176 字节恢复至 48 字节。

**限制**

- 只支持整数秒，不支持 `0.5` 这类小数，也没有 `sleep` 的 `--help`；
- 不引入 `PATH`：命令查找只多试一次 `/name`，仍是“根目录为主”的模型；
- 初版镜像中新增 `sleep` 后多用约 42 块，3200 块的镜像剩余 632 块；
- 命令查找优先当前目录的同名文件，这是“先按原样”的必然结果，已在 PR 说明中记录。

##### 批次 20.3 — shebang 与 `/etc/rc`

`$?` 与 `&&`/`||` 已由主线提交 `e0b1f1c`、`1ea5549`、`20c2095` 交付；本批补齐 20.3 剩下的两项：内核识别 `#!`，以及 `init` 在登录前执行 `/etc/rc`。不新增系统调用，不改磁盘格式，不改既有系统调用的语义。

**交付**

| 文件 | 内容 |
| --- | --- |
| `kernel/exec.c` | `kexec()` 先读目标文件首行：以 `#!` 开头的普通文件改为执行解释器，argv 依次是解释器、该行上的可选单个参数、脚本路径、调用者除 `argv[0]` 以外的参数；原实现改名 `kexec_elf()` |
| `user/sh.c` | `main` 接受脚本路径，`getcmd()` 从指定 fd 读取；脚本模式不打印提示符、跳过以 `#` 开头的行，读到文件末尾时以最后一条命令的状态退出 |
| `user/init.c` | 启动 `login` 之前执行一次 `/etc/rc`（由 `sh` 解释，文件不存在时跳过），失败只打印一行 |
| `mkfs/mkfs.c` | 生成 `/etc/rc`：属主 root、模式 `0755`，内容是创建 `/tmp` |
| `tests/test-shell.py` | 新增 `script` 用例，覆盖启动脚本、`sh file`、shebang、解释器参数、退出状态与四类拒绝 |
| `README.md`、`USER_GUIDE.md`、`docs/README.md` | 脚本与启动脚本的行为、限制和验收记录 |

**设计取舍**

1. **只解析一层。** 解释器本身是脚本时，`kexec_elf()` 因不是 ELF 而失败；不为脚本解释器再递归，避免循环与栈增长。
2. **解释器必须是绝对路径。** 相对路径会依赖调用者的当前目录，`exec` 在这里没有控制权，直接拒绝。
3. **先查执行权限再读字节。** 与 `kexec_elf()` 一致：文件对调用者不可执行时连首行都不读。
4. **首行窗口固定 128 字节。** 窗口内没有换行就拒绝，不把被截断的行当成完整解释器；可选参数上限 64 字节，超出同样拒绝。
5. **缓冲区用一页 `kalloc`，不放在内核栈上。** 内核栈只有一页，`kexec` 已有的栈帧不能再压约 700 字节；每次调用分配并释放，不用静态缓冲区，多核并发安全。
6. **`init` 用 `sh /etc/rc` 而不是直接 `exec`。** 这样脚本不依赖 `#!`，被改写成普通文本也能执行；`#!` 仍然让用户可以直接运行带首行的脚本。
7. **脚本模式跳过 `#` 开头的行。** Shell 没有注释语法，`sh file` 遇到 `#!` 首行或注释行会把它们当命令执行，输出里的 `failed` 还会让 `crash` 用例误判。控制台仍把 `#` 当普通字符，既有行为不变。
8. **`/etc/rc` 的默认内容容忍二次启动。** `/tmp` 已在镜像里时 `mkdir` 失败，`|| echo` 打印一行，不影响登录。

**验收结果**

环境与完整链路见[阶段五整体验收](#stage5-validation)。与本批直接相关的证据：

| 检查 | 结果 |
| --- | --- |
| `test-shell.py --case script`（单核 / 三核） | PASS |
| `test-xv6.py crash`（单核 / 三核） | PASS，5.2 s / 5.4 s |
| 完整 `usertests`（单核 / 三核） | `ALL TESTS PASSED`，128.6 s / 125.1 s |
| `tools/onyxfs.py fsck fs.img` | clean，退出码 0 |
| `tools/onyxfs.py stat fs.img /etc/rc` | `mode 0o0755`、`uid 0`、`size 176` |

镜像：新增 `/etc/rc` 后 `balloc: first 2746`，3200 块中余 454 块，inode 用量加 1。

**限制**

- `#!` 只解析一层，解释器必须是绝对路径，首行只能带一个可选参数；
- 脚本必须对调用者可执行；内核不检查读权限，解释器打开脚本时才可能因权限失败；
- `sh` 的脚本模式不向脚本传递参数，脚本内没有变量、引号和通配符；
- `/etc/rc` 每次启动只执行一次，不在每次重新登录时重跑。

##### 批次 21 — 命令退出状态与输出错误（基础功能 A）

**问题**：用户态命令失败后仍然 `exit(0)`，脚本无法判断一次操作是否成功。`mkdir`、`rm` 遇错停止但最终返回 0，`ls` 的打开、stat 与读取错误不汇总到退出码，`echo`、`cat` 把短写当成成功，也没有给条件命令用的稳定输入。

**交付**

| 文件 | 内容 |
| --- | --- |
| `user/ulib.c`、`user/user.h` | 新增 `writeall(fd, buf, n)`：循环处理短写，全部写完返回 0，负值或无进展的零写返回 -1 |
| `user/echo.c`、`user/cat.c` | 改用 `writeall`，输出失败时打印诊断并返回 1 |
| `user/mkdir.c`、`user/rm.c` | 用法错误返回 2，操作失败返回 1；保持遇错停止，已完成的部分不回滚 |
| `user/ls.c` | 汇总失败：打开、stat、读取失败或目录项不完整都记录下来，处理完所有路径后以 1 退出；诊断改写标准错误 |
| `user/true.c`、`user/false.c` | 新增，分别返回 0 与 1 |
| `Makefile`、`user/help.c` | `UPROGS` 与命令索引登记 `true`、`false` |
| `tests/test-shell.py` | `status` 用例补 `true`/`false` 的条件断言；新增 `codes` 用例 |
| `tests/test-stage3.py` | 非 root 会话补权限拒绝的退出码断言 |
| `README.md`、`USER_GUIDE.md`、`docs/README.md`、`docs/next-plan.md` | 退出状态约定、限制、批次记录、计划状态，并修正两处过时表述 |

**设计取舍**

1. **只覆盖本批列出的命令。** `mkdir`、`rm`、`ls`、`echo`、`cat`、`true`、`false` 遵循 0/1/2 约定；`chmod`、`mv`、`wc`、`grep` 等不动，避免一次改动扩散到既有断言。
2. **`ls` 处理完所有路径再报告失败。** 一次失败不代表其余路径无信息；状态在最后统一给出，脚本据此区分“完整列表”和“部分列表”。
3. **区分三种读取结束。** 目录读取返回 0 是正常结束，负值是读错误，短于一个目录项是截断；后两种都算失败，原实现把它们与正常结束混在一起。
4. **失败不回滚。** `mkdir`、`rm` 保持遇错停止，已创建或已删除的部分保持现状，与既有行为一致。
5. **用法错误用 2。** 与批次 20.2 的 `sleep` 一致，脚本可以区分“参数写错”和“操作失败”。
6. **`true`、`false` 走正常 `UPROGS` 链接。** 不改构建规则，因此每个程序仍带 `ulib`/`printf`/`umalloc`，镜像代价在验收结果里如实记录。

**验收结果**

环境：macOS 27.2.1（arm64）、QEMU 11.1.4、riscv64-elf-gcc 16.2.0、Python 3.12.16、clang-format 21.1.8。

| 命令 | 结果 |
| --- | --- |
| `make fmt && git diff --exit-code` | 无差异 |
| `make test` | 退出码 0 |
| `test-harness.py` / `test-auth.py` / `test-tools.py --qemu` | 21 / 1 / 38 项通过 |
| `test-stage3.py`（单核 / 三核） | 2/2，含新增的权限拒绝退出码断言 |
| `test-shell.py`（单核 / 三核） | 9/9，新增 `codes` 用例 |
| `test-xv6.py dedicated`（单核 / 三核） | 17/17 |
| `test-devlink.py`（单核 / 三核） | 8/8 |
| `test-xv6.py usertests`（单核 / 三核） | `ALL TESTS PASSED`，122.7 s / 125.5 s |
| `test-xv6.py crash`（单核 / 三核） | PASS，4.6 s / 4.9 s |
| 镜像 | `mkfs` 分配由 2746 块增至 2765 块（命令代码变化约 5 块，`true`/`false` 最小链接合计 14 块） |

`codes` 用例用 `testrun` 核对真实退出码：成功 0、缺失路径 1、用法错误 2、资源耗尽 1；`ls` 在一个路径失败时仍列出其余路径并以 1 结束。

未执行：Linux CI 的单核/三核矩阵与 macOS CI 构建，合并前以 PR 的 CI 结果为准。

**评审修复**

PR 的 Linux 单核与三核作业两次在 `mmaptest` 处失败：写最大文件时报 `balloc: out of blocks`，该用例需要约 270 个空闲数据块。

1. **第一次（运行 #107）**：`true`、`false` 按常规方式链接时各占 39 块，镜像余量降到约 307 块；Linux 构建的二进制比 macOS 大约 95 块，余量不足以写最大文件。修复是让这两个程序只链接 `usys.o` 并以 `main` 为入口（与 `forktest` 相同），各降到 7 块。
2. **第二次（运行 #108）**：最小链接后 Linux 的 `mkfs` 仍分配 2940 块（macOS 为 2845 块），可用数据块只有 260 块。根因是 `writeall` 放在 `ulib.c` 里，会链接进全部约 55 个程序，合计约 60 块。修复是把它改成 `user/user.h` 里的 `static inline`，只有 `echo`、`cat` 这类调用者承担代码，macOS 的 `mkfs` 分配降到 2785 块。

同一处还暴露一个约束：最小链接的程序不能使用静态数据。内核不为用户进程设置 `gp`，编译器生成的 gp 相对寻址会触发非法访问（`usertrap(): invalid access`）。`true`、`false` 没有静态数据，`pwd` 的数据全部放在栈上，三个文件都以 `-msmall-data-limit=0` 编译作为防护。

两次修复后重新执行 `make test`，退出码 0：单核与三核各 stage3 2/2、shell 10/10、dedicated 17/17、devlink 8/8、usertests `ALL TESTS PASSED`（127.8 s / 128.4 s）、crash PASS（5.2 s / 5.5 s）。Linux CI 仍以 PR 的运行结果为准。

**限制**

- 约定只覆盖 `mkdir`、`rm`、`ls`、`echo`、`cat`、`true`、`false`、`pwd`；其余命令仍沿用各自旧状态。
- `ls` 的输出错误不参与退出状态：列表输出仍用 `printf`，没有返回状态的输出辅助接口。
- `mkdir`、`rm` 遇错停止且不回滚；`writeall` 失败时可能已经写出前缀，不承诺回滚。
- `writeall` 是 `user/user.h` 里的内联函数，不进 `ulib`；放进库会让每个程序都变大（实测约 60 块）。当前镜像余量约 411 块，后续批次新增程序前必须先看 `df`。

##### 批次 22 — `pwd`（基础功能 B）

**问题**：只有 `chdir`，没有内核 `getcwd`，镜像里也没有 `pwd`；切换目录后无法查询实际位置。

**交付**

| 文件 | 内容 |
| --- | --- |
| `user/pwd.c` | 新增用户态 `pwd`：用 `.` 与各级父目录的 `(dev, ino)` 逐层还原绝对路径 |
| `Makefile` | `UPROGS` 登记 `_pwd`；与 `true`/`false` 一样只链接 `usys.o`，并以 `-msmall-data-limit=0` 编译 |
| `user/help.c` | 命令索引新增 `pwd` |
| `tests/test-shell.py` | 新增 `pwd` 用例 |
| `tests/test-stage3.py` | alice 会话补不可读父目录的失败断言 |
| `README.md`、`USER_GUIDE.md`、`docs/README.md`、`docs/next-plan.md` | 行为、限制、批次记录与计划状态；README 的程序计数更正为 58（主线原写 54，而 `UPROGS` 实际为 55） |

**设计取舍**

1. **不加 `getcwd`。** 第一版只在用户态还原路径，不改内核，也不让 Shell 维护可能过期的路径字符串。
2. **不调用 `chdir`。** 每一层用 `up + ".."` 打开父目录、用 `up + "../" + name` 检查候选项，只保存有界路径与常数个 fd，每层处理后关闭不再使用的 fd。
3. **用目录身份识别根与名字。** 父目录与当前目录的 `(dev, ino)` 相同即为根；扫描父目录时按 `(dev, ino)` 匹配条目，并跳过 `.` 与 `..`。
4. **失败而不是猜测。** 工作目录已删除、父目录无法 stat/打开/读取、找不到对应条目、读取出错或目录项不完整、路径超过 `MAXPATH`、遍历无法继续，都打印诊断并返回 1，不输出截断或虚构的路径；结束时复核 `.` 的身份，变化则失败。
5. **只链接 `usys.o`，数据放在栈上。** 库会带来约 32 块镜像开销；同时最小链接的程序不能使用静态数据（内核不为用户进程设置 `gp`），因此以 `-msmall-data-limit=0` 编译作为防护。
6. **退出状态沿用批次 21 的约定**：成功 0，失败 1，用法错误 2。

**验收结果**

环境：macOS 27.2.1（arm64）、QEMU 11.1.4、riscv64-elf-gcc 16.2.0、Python 3.12.16、clang-format 21.1.8。以下为批次 21 评审修复与批次 22 合并后的完整验证。

| 命令 | 结果 |
| --- | --- |
| `make fmt && git diff --exit-code` | 无差异 |
| `make test` | 退出码 0 |
| `test-harness.py` / `test-auth.py` / `test-tools.py --qemu` | 21 / 1 / 38 项通过 |
| `test-stage3.py`（单核 / 三核） | 2/2，含新增的不可读父目录断言 |
| `test-shell.py`（单核 / 三核） | 10/10，新增 `pwd` 用例 |
| `test-xv6.py dedicated`（单核 / 三核） | 17/17 |
| `test-devlink.py`（单核 / 三核） | 8/8 |
| `test-xv6.py usertests`（单核 / 三核） | `ALL TESTS PASSED`，127.8 s / 128.4 s |
| `test-xv6.py crash`（单核 / 三核） | PASS，5.2 s / 5.5 s |
| 镜像 | `mkfs` 分配 2785 块（批次 21 之后 2765 块，`pwd` 增加 20 块）；启动后 `df` 为 2789/3200 块（余 411）、inode 71/200 |

`pwd` 用例覆盖：根目录、家目录、嵌套与 `..`、恰好 14 字节的名字、运行后相对路径仍可用、已删除的工作目录、用法错误、重复运行 50 次后 `check --stats` 的 fd 与 VMA 计数不变，以及逐层加深到无法表达时报错而不输出截断路径。

未执行：Linux CI 的单核/三核矩阵与 macOS CI 构建，合并前以 PR 的 CI 结果为准。

**限制**

- 目录可搜索但不可读时，`chdir` 能成功而 `pwd` 失败；需要只凭搜索权限工作的 `getcwd` 时另开内核设计。
- 层级深到无法用不超过 `MAXPATH` 的相对路径回到根（约 42 层）时返回 1，这是“不调用 `chdir`”的必然结果。
- 不承诺并发改名下的原子快照；结束时复核 `.` 的身份，不一致即失败，不重试。
- `pwd` 只链接 `usys.o`，因此不能使用库函数；同类程序新增静态数据时必须同时保留 `-msmall-data-limit=0`。

##### 批次 23 — `O_EXCL` 与最小 `cp`（基础功能 C）

**问题**：`open` 只能“创建或打开”，没有“名称必须不存在”的原子判定；镜像里也没有 `cp`，复制只能靠 `cat >` 手工完成，既可能覆盖已有文件，也无法在并发下保证只有一个创建者。

**交付**

| 文件 | 内容 |
| --- | --- |
| `kernel/fcntl.h` | 新增 `O_EXCL`（`0x1000`），与既有标志不冲突 |
| `kernel/sysfile.c` | `create()` 增加 `excl` 参数；`sys_open()` 只在带 `O_CREATE` 时接受 `O_EXCL`，单独使用直接返回 -1；`mkdir`/`mknod` 传 0 |
| `user/cp.c` | 新增最小 `cp SOURCE DEST`：只复制普通文件，目标必须不存在 |
| `user/excltest.c` | 新增 `O_EXCL` 自检，纳入 `dedicated` |
| `Makefile`、`user/help.c` | `UPROGS`、最小链接规则、命令索引 |
| `tests/test-shell.py`、`tests/test-stage3.py`、`tests/test-xv6.py` | `cp` 用例、权限拒绝断言、`excltest` 纳入 `DEDICATED` |
| `README.md`、`USER_GUIDE.md`、`docs/README.md`、`docs/next-plan.md` | 行为、限制、批次记录与计划状态 |

**设计取舍**

1. **判定在父目录锁内完成。** `create()` 本来就在持有父目录 inode 锁时查找名字并 `dirlink()`；`excl` 只是把“已存在”从“返回该 inode”改成“失败”。两个进程创建同名时，同一把锁保证只有一个成功。
2. **任何已存在的条目都拒绝。** 普通文件、目录、设备、硬链接，以及 14 字节截断形成的别名，都经过同一次 `dirlookup()`；被拒绝的条目不会被打开、截断或追加。
3. **`O_EXCL` 单独使用返回 -1，而不是被忽略。** 忽略会让调用者误以为排他生效。
4. **`cp` 不覆盖、不递归、不保留权限与时间戳。** 第一版只复制普通文件；源是目录或设备时失败。
5. **失败时保留目标。** 读或写失败后目标可能只有部分内容，`cp` 报告这一点但不去 `unlink`：共享目录里这个名字可能已经被别的进程换成了别的文件。
6. **`cp` 与 `excltest` 只链接 `usys.o`。** 与 `true`/`false`/`pwd` 相同，库会带来约 32 块镜像开销；数据全部在栈上，并以 `-msmall-data-limit=0` 编译。

**验收结果**

环境：macOS 27.2.1（arm64）、QEMU 11.1.4、riscv64-elf-gcc 16.2.0、Python 3.12.16、clang-format 21.1.8。

| 命令 | 结果 |
| --- | --- |
| `make fmt && git diff --exit-code` | 无差异 |
| `make test` | 退出码 0 |
| `test-harness.py` / `test-auth.py` / `test-tools.py --qemu` | 21 / 1 / 38 项通过 |
| `test-stage3.py`（单核 / 三核） | 2/2，含新增的权限拒绝断言 |
| `test-shell.py`（单核 / 三核） | 11/11，新增 `cp` 用例 |
| `test-xv6.py dedicated`（单核 / 三核） | 18/18，新增 `excltest`（约 1.0 s） |
| `test-devlink.py`（单核 / 三核） | 8/8 |
| `test-xv6.py usertests`（单核 / 三核） | `ALL TESTS PASSED`，123.1 s / 126.9 s |
| `test-xv6.py crash`（单核 / 三核） | PASS，5.4 s / 5.5 s |
| 镜像 | `mkfs` 分配 2813 块（批次 22 之后 2785 块，`cp` 与 `excltest` 各约 14 块）；启动后 `df` 为 2816/3200 块（余 384）、inode 73/200 |

`cp` 用例覆盖：用法错误、空文件、跨多块文件逐字节一致、目标已存在时原文件不变、源是目录或不存在、目标是源的硬链接别名、三个并发创建只有一个成功、资源耗尽时失败且不留名称。`excltest` 固定了三个规则：已存在的名称被拒绝、`O_EXCL` 不带 `O_CREATE` 被拒绝、描述符耗尽时排他创建失败并留下一个空文件。

未执行：Linux CI 的单核/三核矩阵与 macOS CI 构建，合并前以 PR 的 CI 结果为准。

**限制**

- 排他创建不保证整个 `open` 无副作用：inode 建好之后若因 fd 或 file 表耗尽而失败，会留下一个空文件。`excltest` 把这一行为固定下来；要消除它需要先预留描述符并单独评审回滚。
- `cp` 不是原子复制：大文件跨多个日志事务，断电不保证完整；源文件并发修改时不提供快照。
- 不支持覆盖、递归、目录目标推断、权限与时间戳保留。
- `O_EXCL` 只对 `open` 有效，`mkdir` 与 `mknod` 不接受这个标志。

##### 批次 24 — `umask`（基础功能 D）

**问题**：新文件固定 0644、新目录固定 0755，进程无法在创建时预先收紧权限；共享目录里只能“先公开创建、再 `chmod`”，中间存在一段权限窗口。

**交付**

| 文件 | 内容 |
| --- | --- |
| `kernel/syscall.h`、`kernel/syscall.c` | 新增 `SYS_umask`（56）并登记分发 |
| `kernel/sysproc.c` | `sys_umask()`：设置掩码并返回旧值；负数或超出 `0777` 返回 -1 且不改变状态 |
| `kernel/proc.h`、`kernel/proc.c` | `struct proc` 增加 `umask` 字段：分配时置 0、fork 继承、槽位回收时清零；exec 保留 |
| `kernel/sysfile.c` | 新 inode 的模式按 `0644 & ~mask`、`0755 & ~mask` 初始化；设备节点保持原有模式 |
| `user/usys.pl`、`user/user.h` | 用户态桩与声明 |
| `user/sh.c` | 内建 `umask`：无参数显示当前值，带八进制参数设置；非法值报错并返回 2 |
| `tests/test-syscalls.py`、`Makefile` | 新增宿主测试：头文件、分发表与用户态桩三处的系统调用清单必须一致；纳入 `test-common` |
| `tests/test-shell.py`、`tests/test-stage3.py` | `umask` 用例，以及非 root 会话下的权限断言 |
| `README.md`、`USER_GUIDE.md`、`docs/README.md`、`docs/next-plan.md` | 行为、限制、批次记录与计划状态 |

**设计取舍**

1. **只在新 inode 初始化时应用。** 打开已有文件、`chmod`、`mkfs` 预置文件都不受影响，磁盘格式不变。
2. **保持现有默认值。** 掩码作用于 0644 与 0755，而不是 POSIX 的 0666 与 0777，因此 `umask 0` 的行为与改动前完全一致。
3. **root 也受自己掩码约束。** 模式在 `create()` 里一次定好，不存在“先公开创建再收紧”的窗口。
4. **设备节点保持原模式。** `mknod` 仍按既有契约创建，只有普通文件与目录受掩码影响。
5. **fork 继承、exec 保留、槽位回收清零。** 子进程不会比父进程更宽松，复用进程槽时不会带上旧掩码。
6. **掩码只有进程自己能改。** 没有跨进程修改掩码的系统调用，调用者也不会同时跑在两个 hart 上，所以字段的读写不加进程锁，与 `mycred()` 读 uid/gid 同理。
7. **Shell 内建在父进程执行。** 外部程序改不了父 Shell 的掩码；显示当前值时用启动时 `umask(0)` 读回再设回的本地副本，此时还没有子进程。
8. **登记完整性由宿主测试守护。** 新增系统调用要在头文件、分发表和用户态桩三处同步登记，漏掉一处只会在运行时暴露，因此用 `tests/test-syscalls.py` 比较三份清单。

**验收结果**

环境：macOS 27.2.1（arm64）、QEMU 11.1.4、riscv64-elf-gcc 16.2.0、Python 3.12.16、clang-format 21.1.8。

| 命令 | 结果 |
| --- | --- |
| `make fmt && git diff --exit-code` | 无差异 |
| `make test` | 退出码 0 |
| `test-harness.py` / `test-auth.py` / `test-syscalls.py` / `test-tools.py --qemu` | 21 / 1 / 5 / 38 项通过 |
| `test-stage3.py`（单核 / 三核） | 2/2，含新增的掩码断言 |
| `test-shell.py`（单核 / 三核） | 12/12，新增 `umask` 用例 |
| `test-xv6.py dedicated`（单核 / 三核） | 18/18 |
| `test-devlink.py`（单核 / 三核） | 8/8 |
| `test-xv6.py usertests`（单核 / 三核） | `ALL TESTS PASSED`，125.0 s / 125.9 s |
| `test-xv6.py crash`（单核 / 三核） | PASS，5.4 s / 5.5 s |
| 镜像 | `mkfs` 分配 2825 块（批次 23 之后 2813 块，`sh` 的内建增加约 12 块）；启动后 `df` 为 2828/3200 块（余 372）、inode 73/200 |

`umask` 用例覆盖：默认 0、022 不改变 0644、077 让新文件变 0600、新目录变 0700、子进程继承、脚本里的掩码不影响父 Shell、非法值不改变状态且返回 2、已有文件与 `chmod` 不受影响。`test-stage3.py` 在 alice 会话验证非 root 身份同样受掩码约束、掩码 0777 时留下无权限位的文件，并确认 bob 读不到 alice 用 077 建的文件。

未执行：Linux CI 的单核/三核矩阵与 macOS CI 构建，合并前以 PR 的 CI 结果为准。

**限制**

- 掩码为 `0777` 时，inode 会被创建，随后的 `open` 因权限检查失败，留下一个没有任何权限位的文件；这一行为已在测试中固定。
- 只影响新建的 inode：已有文件、`chmod`、`mkfs` 预置文件与设备节点都不受掩码影响。
- 没有按用户或登录设置的默认掩码，登录后仍是 0。
- Shell 内建必须单独占一行；`umask 077; cmd` 这样的写法不会生效。
- 镜像余量已经很薄：`sh` 增大后 macOS 只剩 372 块，Linux 构建再多约 95 块，而 `mmaptest` 需要约 270 个空闲数据块。批次 25 的 Shell 改动动手前必须先复核 `df`。

##### 容量调整 — `FSSIZE` 3200 → 3600

**问题**：批次 21–24 之后镜像只剩约 372 个空闲块，Linux 构建再多约 95 块，而 `mmaptest` 写最大文件需要约 270 个空闲数据块（实测 272 块空闲仍通过）。批次 25 的 Shell 改动会继续增大 `sh`，余量已不足以容纳后续批次。

**行为变化**

- `kernel/param.h`：`FSSIZE` 由 3200 提到 3600，数据区由 3153 块变为 3553 块，镜像由 3.125 MiB 变为 3.52 MiB。
- 元数据仍是 47 块（boot、super、log 31、inode 13、bitmap 1），位图仍是一块（`BPB = 8192`）。
- 磁盘格式不变。旧镜像仍可读写，但 `check` 会报告 superblock size 与 `FSSIZE` 不一致，重建镜像即可。

**评估**

| 项 | 影响 |
| --- | --- |
| 日志 | `LOGBLOCKS = MAXOPBLOCKS * 3`，与磁盘大小无关，不变 |
| 缓冲缓存 | `NBUF = MAXOPBLOCKS * 3`，与磁盘大小无关，不变 |
| 内存 | 位图仍是一块，镜像不加载进内存，不变 |
| inode | `NINODES = 200` 不变，仍可能先于数据块耗尽 |
| 镜像体积 | 3.125 MiB → 3.52 MiB |
| 磁盘满类用例 | 需要填满的空间变大，`fslimit` 与 `usertests` 的磁盘满用例略慢 |

**验收结果**

环境：macOS 27.2.1（arm64）、QEMU 11.1.4、riscv64-elf-gcc 16.2.0、Python 3.12.16、clang-format 21.1.8。

| 命令 | 结果 |
| --- | --- |
| `make fmt && git diff --exit-code` | 无差异 |
| `make test` | 退出码 0 |
| `test-harness.py` / `test-auth.py` / `test-syscalls.py` / `test-tools.py --qemu` | 21 / 1 / 5 / 38 项通过 |
| `test-stage3.py`（单核 / 三核） | 2/2 |
| `test-shell.py`（单核 / 三核） | 12/12 |
| `test-xv6.py dedicated`（单核 / 三核） | 18/18 |
| `test-devlink.py`（单核 / 三核） | 8/8 |
| `test-xv6.py usertests`（单核 / 三核） | `ALL TESTS PASSED`，124.6 s / 126.2 s |
| `test-xv6.py crash`（单核 / 三核） | PASS，5.5 s / 5.6 s |
| 镜像 | `mkfs` 分配 2825 块，总量 3600 块；启动后 `df` 为 2828/3600 块（余 772）、inode 73/200 |

未执行：Linux CI 的单核/三核矩阵与 macOS CI 构建，合并前以 PR 的 CI 结果为准。

**限制**

- 容量变大不改变 inode 上限，`NINODES` 仍是 200。
- 这只是容量调整，不改变目录项上限、`dirlink()` 的 O(n²) 建目录代价等既有边界。
- 旧镜像在新内核上仍可读写，但 `check` 会报 superblock size 与 `FSSIZE` 不一致。

##### 批次 25 — 目录重命名、崩溃恢复与 Shell 展开

**问题**

- `rename` 只支持普通文件，目录改名只能靠复制；批次 20.1 也只做了日志事务审查，没有实测崩溃路径。
- Shell 没有引号、`$NAME` 与通配符：带空格的名字无法作为一个参数，`*.txt` 之类的写法不可用。

**交付**

| 子项 | 文件 | 内容 |
| --- | --- | --- |
| 25.1 目录重命名 | `kernel/sysfile.c`、`kernel/fs.c`、`kernel/defs.h` | 新增 `readdotdot()`、`writedotdot()`、`inside()`；`rename1()` 接受目录，跨父目录时改写 `..` 并调整两个父目录的 nlink，移进自身或目标已存在时拒绝；`iget()` 改为导出 |
| 25.1 | `user/renametest.c`、`user/mv.c`、`user/help.c` | 目录改名、跨目录、nlink、`..`、环路与占用名称的用例；`mv` 与帮助文本更新 |
| 25.2 崩溃路径 | `tests/test-xv6.py` | 新增 `rename` 崩溃用例并纳入 `crash`：宿主用 `onyxfs put` 写入改名循环脚本，QMP 停机捕获已提交事务后杀 QEMU，重启后断言两个名字恰好存在一个且内容完好 |
| 25.3 Shell | `user/sh.c` | 分词器识别引号；`expand()` 去引号并展开 `$?`/`$NAME`；`globarg()` 读目录做 `*`/`?` 匹配并排序；`export` 内建与变量表；`EXEC` 先展开再 `exec` |
| 25.3 | `tests/test-shell.py` | 新增 `expand` 与 `mv` 用例 |
| 文档 | `README.md`、`USER_GUIDE.md`、`docs/README.md`、`docs/next-plan.md` | 行为、边界与批次记录 |

**设计取舍**

1. **判定与写入在同一把锁、同一个事务里。** 目录改名的两步目录项改写、`..` 改写与两处 nlink 更新都在 `sys_rename()` 的 `begin_op()`/`end_op()` 之间，崩溃恢复后要么旧名字存在，要么新名字存在。
2. **环路检查沿 `..` 向上走。** `rename_unlink_lock` 保证期间没有别的进程改 `..`；`dp1`、`dp2` 与被移动的 `ip` 已经持锁，向上走时遇到它们不再加锁，因此不会死锁。第一版漏了 `ip`，`renametest` 直接超时，修正后才通过。
3. **目录不占用已存在的名称。** 目标是文件或目录都拒绝；替换仍然只对普通文件开放。
4. **崩溃用例的脚本由宿主写入。** 在控制台逐行敲几百行会主导用例时长，改用 `tools/onyxfs.py put`。
5. **引号在分词阶段只负责“不拆开”。** 去引号与展开都在 `EXEC` 里做，解析树与既有语法用例不变；未闭合的引号在 `parsecmd()` 报语法错误。
6. **变量只存在于 Shell。** `exec` 没有环境块，子进程与脚本都看不到变量；`export` 是设置变量的唯一入口。
7. **通配只匹配路径最后一段。** 目录前缀按字面使用，匹配结果按名字排序，没有匹配时保留原样；展开后的参数总数受 `MAXARG` 限制。
8. **既有上限不变。** 99 字符输入、100 个解析节点与解析阶段的 `MAXARGS`（10）都没有调整。

**验收结果**

环境：macOS 27.2.1（arm64）、QEMU 11.1.4、riscv64-elf-gcc 16.2.0、Python 3.12.16、clang-format 21.1.8。

| 命令 | 结果 |
| --- | --- |
| `make fmt && git diff --exit-code` | 无差异 |
| `make test` | 退出码 0 |
| `test-harness.py` / `test-auth.py` / `test-syscalls.py` / `test-tools.py --qemu` | 21 / 1 / 5 / 38 项通过 |
| `test-stage3.py`（单核 / 三核） | 2/2 |
| `test-shell.py`（单核 / 三核） | 14/14，新增 `mv` 与 `expand` |
| `test-xv6.py dedicated`（单核 / 三核） | 18/18，`renametest` 约 1.2 s |
| `test-devlink.py`（单核 / 三核） | 8/8 |
| `test-xv6.py usertests`（单核 / 三核） | `ALL TESTS PASSED`，127.4 s / 129.6 s |
| `test-xv6.py crash`（单核 / 三核） | PASS，8.0 s / 7.6 s，含新增的 `rename` 崩溃用例 |
| 镜像 | `mkfs` 分配 2841 块（`sh` 增加约 13 块）；启动后 `df` 为 2844/3600 块（余 756）、inode 73/200 |

`mv` 用例覆盖：文件改名与替换、用法与缺失源、目录同目录改名、跨目录移动后 `pwd` 能还原路径、移进自身、占用已有名称。`expand` 用例覆盖：三种引号写法、引号内的分号与 `$?`、未闭合引号、变量展开与单引号、不存在的变量、`export` 列表、非法赋值返回 2、`*`/`?` 匹配与排序、加引号的模式、无匹配、目录前缀。

未执行：Linux CI 的单核/三核矩阵与 macOS CI 构建，合并前以 PR 的 CI 结果为准。

**限制**

- 目录改名不能占用已存在的名称，也不支持跨文件系统（本就不支持）。
- 崩溃用例只覆盖普通文件的改名；目录改名的崩溃路径没有单独实测。
- 变量不传给子进程；最多 16 个变量，名字 31 字节、值 95 字节。
- 通配只匹配最后一段，没有字符类与反斜杠转义，也不递归；展开后的参数总数不能超过 `MAXARG`。
- 引号不支持反斜杠转义；`export` 的值按整行取。

##### 批次 26 — 诊断与开发设施遗留

**问题**

- `check` 只审计进程、VMA、fd、inode 与位图，页表叶子与 `page_ref` 引用计数之间没有逐页对照，COW 共享页多计或少计不会被发现（16.2）。
- DevLink 的 `exec` 把输出写进客户机临时文件，命令退出后才回传，长命令在宿主侧看不到进度（17.3）。
- `prof` 固定每 100 ms 采一个 PC，短用例样本太少，无法判断热点（18）。
- `failctl` 只有 `kalloc` 与 `copyout`，文件写入与目录项创建的错误路径无法按需触发（19 第二批）。

**交付**

| 子项 | 文件 | 内容 |
| --- | --- | --- |
| 26.1 页表审计 | `kernel/check.c`、`kernel/kalloc.c`、`kernel/defs.h` | `kmem_ref_snapshot()` 单锁快照 `page_ref`；`check_pagetables()` 遍历内核与各进程页表，逐页比较页表引用与引用计数；`stats` 追加 `pt_user_leaf`/`pt_kernel_leaf`/`pt_tables`/`pt_private`/`pt_mismatch` |
| 26.1 测试 | `user/check.c`、`tests/test-xv6.py` | `check --share` 先 fork 一个阻塞在管道上的子进程，使 COW 共享页在扫描期间保持引用计数 2；`check` 专用用例在普通扫描后再跑一次 `--share` |
| 26.2 流式 exec | `user/agent.c`、`tools/onyxctl.py` | 新增 `exec-stream` 请求（类型 7）与分块响应（类型 8\|0x80）：stdout/stderr 合并到管道，边读边发，最后发 16 字节响应（状态、tick、已发送字节、丢弃字节）；`Client.exec_stream()` 与 `exec --stream` |
| 26.2 测试 | `tests/test-devlink.py` | 新增 `stream`（先 echo 再 sleep 2 再 echo，断言首块在退出前约 2 秒到达）、`stream-limits`（40000 字节只发 32768、其余计入 dropped）、`stream-failure`、`cli-stream` |
| 26.3 细粒度采样 | `kernel/prof.h`、`kernel/prof.c`、`kernel/trap.c`、`kernel/defs.h` | `PROF_RATE` 设置 100–100000 us 采样间隔（0 恢复 100 ms）；每 hart 记录下一次 100 ms tick 截止时间，早于 tick 的中断只采样 PC，不推进 `ticks`、不计 CPU 时间、不 yield |
| 26.3 用户态与测试 | `user/prof.c`、`user/proftest.c` | `prof rate US`、`prof run -i US`；报告写明近似采样与样本数，样本少于 10 提示不足以判断；`proftest` 断言非法间隔被拒绝、1 ms 间隔在 2 tick 内样本充足且 CPU tick 不被放大 |
| 26.4 故障点 | `kernel/fail.h`、`kernel/fail.c`、`kernel/fs.c`、`kernel/log.c` | 新增 `writei`、`dirlink`、`log_commit` 故障点（`NFAIL=5`）；`writei`/`dirlink` 在修改状态前返回 -1；`commit()` 返回 int，`log_commit` 在写任何块前返回失败并保留待提交事务，`end_op`/`begin_op`/`sync` 按重试语义处理 |
| 26.4 测试 | `user/failtest.c` | 新增 6 个场景（共 11 个）：普通写入、create、mkdir 在注入下失败、注入自动过期、无残留；`log_commit` 延迟提交后由下一次写入与 `sync()` 分别重试成功；每项后用 `kcheck()` 断言零违规 |
| 文档 | `README.md`、`USER_GUIDE.md`、`docs/README.md`、`docs/next-plan.md` | 命令、DevLink 协议、限制、批次记录与计划状态 |

**设计取舍**

1. **页表审计只统计“拥有的引用”。** 内核身份映射 `[KERNBASE, PHYSTOP)` 与所有地址空间共享的 trampoline 页不计入每页引用；根表按 satp 单独计一次。共享页（`page_ref > 1`）只可能来自 `kref()`，所以要求页表引用数与 `page_ref` 完全相等；`page_ref = 1` 且没有页表引用的页（pipe 缓冲、virtio 队列、`sys_exec`/`psinfo` 临时缓冲）单独计入 `pt_private` 放行，不把无法枚举的内核私有分配误报为泄漏。
2. **`--share` 用确定性的阻塞子进程制造共享页。** 子进程阻塞在管道读上，父进程扫描期间它仍持有父子共享页的映射；扫描结束后父进程写一个字节放行，不依赖 Shell 后台作业的时序。
3. **细采样复用每个 hart 唯一的 `stimecmp`。** 只把“下一次 tick 截止时间”提前到采样时刻，并用 `next_tick[]` 区分完整 tick 与仅采样中断；只有完整 tick 推进 `ticks`、`u_ticks`/`k_ticks` 并触发调度，因此细间隔不会放大 CPU 时间统计。微秒换算按 QEMU virt 的 10 MHz timebase。
4. **流式输出新增协议类型而不是改写 `exec` 响应。** 默认 `exec` 的临时文件路径、分离 stdout/stderr 与 32 KiB 上限完全不变；流式模式合并两个通道换取单管道与单线程 agent 的简单性。超过 32 KiB 后继续从管道读取并丢弃，避免子进程阻塞在满管道上；流式请求不重试，避免重复执行有副作用的命令。
5. **第二批故障点按“失败可重试、不留下半写状态”加入。** `writei`/`dirlink` 在入口返回 -1，`create`、`link`、`mkdir`、`filewrite` 已有清理或错误返回；`unlink` 与 `rename` 把目录项写入当作不可失败（直接 `panic`），已如实列为限制。`log_commit` 在 `commit()` 写入任何日志块或家块之前返回 -1：`log.lh` 与 pin 住的缓冲保持不变，磁盘仍是旧的完整状态，事务没有半写；下一次 FS 操作的 `end_op()` 会连同新事务一起提交，日志空间不足时 `begin_op()` 自己重试提交，`sync()` 则循环到日志清空，避免等待一个不会发生的提交。重试前崩溃会整笔丢失该事务并回到旧状态，与日志的原子性一致。

**验收结果**

环境：macOS 27.3（arm64）、QEMU 11.1.4、riscv64-elf-gcc 16.2.0、Python 3.13.12、clang-format 21.1.8。

| 命令 | 结果 |
| --- | --- |
| `make fmt && git diff --exit-code` | 无差异 |
| `make test` | 退出码 0 |
| `test-harness.py` / `test-auth.py` / `test-syscalls.py` / `test-tools.py --qemu` | 21 / 1 / 5 / 38 项通过 |
| `test-stage3.py`（单核 / 三核） | 2/2 |
| `test-shell.py`（单核 / 三核） | 14/14 |
| `test-xv6.py dedicated`（单核 / 三核） | 18/18，`check` 先普通扫描再 `--share` 扫描，均 `violations=0`、`pt_mismatch=0`；`proftest` 约 6.7 s，1 ms 间隔在 2 tick 内约 133 个样本、CPU tick 只增加 2；`failtest` 11 个场景 |
| `test-devlink.py`（单核 / 三核） | 12/12，新增 `stream`、`stream-limits`、`stream-failure`、`cli-stream`；首块约 2.1 s 早于退出到达 |
| `test-xv6.py usertests`（单核 / 三核） | `ALL TESTS PASSED`，134.1 s / 137.4 s |
| `test-xv6.py crash`（单核 / 三核） | PASS，9.0 s / 8.4 s |
| 镜像 | `mkfs` 分配 2874 块（批次 25 为 2841 块，新增 33 块来自 `prof`/`proftest`/`check`/`failtest`/`agent`）；启动后 `df` 为 2877/3600 块（余 723）、inode 73/200 |

`check --share` 的统计显示共享页场景下 `pt_user_leaf` 由 39 增至 45、`pt_private` 由 3 增至 4（子进程阻塞读持有的管道页），`pt_mismatch=0`。`failtest` 的 6 个新场景在每次注入后调用 `kcheck()`，均无违规；`log_commit` 场景确认只读 `open` 不消耗注入、延迟提交后由下一次写入与 `sync()` 分别重试成功。

未执行：Linux CI 的单核/三核矩阵与 macOS CI 构建；推送后以 GitHub Actions 结果为准。

**限制**

- 页表审计是 best-effort 快照；内核私有分配只按“引用计数 1 且无页表引用”放行，无法区分同形态的引用泄漏。
- 细粒度采样的微秒换算基于 QEMU virt 10 MHz timebase，未在真实硬件验证；周期只在当前 hart 立即生效，其他 hart 最迟在下一个 100 ms tick 跟上。
- 流式 `exec` 合并 stdout/stderr，上限 32 KiB，超出部分只计数不发送，失败不重试。
- `writei` 注入对 `sys_unlink`（`unlink: writei`）与 `rename1` 的替换/跨目录分支（`rename: writei target/source/dotdot`）会触发内核 panic；`log_commit` 注入的重试前崩溃语义只做了设计说明与常规回归，没有单独加崩溃用例实测。

##### 批次 27（可选）— 娱乐功能 `toy`

**问题**

- 系统缺少轻量、可重复、纯用户态的娱乐内容；[娱乐功能开发设计](#entertainment-functions-design) 的 T1–T4 尚未实施，也没有独立娱乐镜像与回归入口。

**交付**

| 子项 | 文件 | 内容 |
| --- | --- | --- |
| T1 入口与公共工具 | `user/toy.c`、`user/toy_util.c/.h`、`user/toy_fortune.c`、`user/toy_postcard.c` | 统一入口 `toy`、索引与 `selftest`；有界输出缓冲与 `writeall`、严格无符号解析、xorshift32、分块行读取与 4096 字节上限读取；24 条签语与 `--seed`；明信片折行、控制字符清洗、8 行 × 38 列与截断标记、右对齐黑曜石邮戳 |
| T1 可选镜像 | `Makefile`、`user/help.c` | 新增 `TOYS`/`fs-toys.img`/`qemu-toys`/`test-toys`，`clean` 清理娱乐镜像；`help` 仅在 `/toy` 存在时列出 `toy`；默认 `UPROGS` 与 `fs.img` 不含 `toy` |
| T2 迷宫 | `user/toy_maze.c` | 21×11 页表洞穴；迭代回溯 + 种子洗牌方向生成连通树与死路；最远出口、死路优先的三张纸条与三个碎片；`w/a/s/d/h/q`、有界行读取、单动作校验、BFS 提示（校验实际刻通边）、结果卡与“空手通关”结语；自检覆盖连通性、道具合法、提示解题、撞墙、回放一致 |
| T3 水族箱 | `user/toy_aquarium.c` | 60×18 字符缸；当前 UID 最多 8 条按 PID 排序的鱼（RUNNING/RUNNABLE 游动、SLEEPING 吐泡、STOPPED `[z]`、ZOMBIE `x_x`）；空闲内存水位、磁盘增量有界气泡（最多 3）、`### obsidian ### idle is fine`；名字清洗截断；`pause(10)` 1 Hz；默认编号快照与 `--ansi` 清屏；合成快照自检含计数回退与采样失败 |
| T4 生命游戏 | `user/toy_life.c` | 40×12 双缓冲 B3/S23、边界外为空；`glider`/`blinker`/`block` 固定图案、`--steps 0..100`、`generation / alive` 页脚；`--ansi` 用 `pause(5)` 以 2 Hz 重绘；自检覆盖静物、周期 2、滑翔机 4 代平移 (+1,+1)、边缘消亡与空盘面 |
| 测试 | `tests/test-toys.py`、`Makefile`、`.github/workflows/test.yml` | 每次重建 `fs-toys.img` 并写入输入夹具；root 与 alice 两个会话；固定种子快照、明信片空/换行/控制字符/折行/截断/容量、迷宫交互撞墙 + 提示 + 自动解题 + 非法与超长输入、生命游戏图案、水族箱帧/ANSI/参数、Ctrl-C 与 Ctrl-Z/fg、UID 过滤、`check --stats`；`make test-toys` 与 CI 接入 |
| 文档 | `README.md`、`USER_GUIDE.md`、`docs/README.md`、`docs/next-plan.md` | 可选镜像构建与运行、命令、设计状态、批次记录与镜像预算 |

**设计取舍**

1. **默认镜像与娱乐镜像彻底分开。** `toy` 不进入 `UPROGS`，默认 `make qemu`、`fs.img` 与 `make test` 都不变；`make fs-toys.img` 用同一 `mkfs` 追加 `_toy`，`make qemu-toys` 复用同一内核与 QEMU 参数只替换磁盘。`help` 通过 `open("/toy")` 判断是否显示该条目，默认镜像的索引与计数保持原样。
2. **镜像与静态预算按实测收敛。** `mkfs` 会把整个 ELF（含调试段）写入镜像，因此 `toy` 目标文件以 `-g0` 编译，`_toy` 从约 193 KiB 降到 64,280 字节（63 块），`fs-toys.img` 比 `fs.img` 多 64 块（64 KiB，低于 96 KiB 目标）。各模块共享一个 2 KiB 输出缓冲，水族箱不再复制整张 `psinfo` 表，静态 `.bss` 为 20,152 字节（约 19.7 KiB，低于 32 KiB 目标）；最大单帧（水族箱）实测约 1.2 KiB。
3. **单页用户栈约束。** 迷宫生成/BFS 的临时数组、输出缓冲、`psinfo` 快照全部放静态区；早期版本在 `selftest` 中因 `mz_generate()` 的局部数组叠加超过一页栈而触发 `usertrap(): invalid access`，改为静态区后通过。
4. **迷宫要真正有死路。** 固定方向顺序的迭代回溯会退化成蛇形单通路；改为每帧用种子洗牌四个方向，既保证 50 个格子全部连通，又产生分叉与死路。提示只比较“到出口距离少 2”还不够——隔墙相邻的格子可能在另一分支上更近，因此提示同时要求中间墙已刻通；`selftest` 的自动沿提示通关用例捕获了这个错误。
5. **输入与输出都有界。** 所有输出先写入 2 KiB 缓冲再 `writeall`，溢出或写失败返回非 0；`postcard` 把制表符换成空格、ESC/控制/非 ASCII 换成 `?`，最多 8 行 × 38 列，读满 4096 字节即停止并把达到上限视为截断；迷宫使用分块行读取器，超长行整行丢弃并只报一次错误。
6. **动画让出 CPU，终端状态最小化。** 水族箱用 `pause(10)`（1 Hz）、生命游戏 ANSI 模式用 `pause(5)`（2 Hz）；停止/继续时 `pause()` 返回 -1，下一帧重新采样而不补播。`--ansi` 只发送清屏与光标归位，默认模式不输出 ESC。
7. **测试入口独立。** `test-toys.py` 自己重建 `fs-toys.img` 并用 `onyxfs.py put` 写入夹具，不复用会重建 `fs.img` 的既有用例路径；`make test-toys` 不并入 `make test`，由 CI 单独执行。

**验收结果**

环境：macOS 27.3（arm64）、QEMU 11.1.4、riscv64-elf-gcc 16.2.0、Python 3.13.12、clang-format 21.1.8。

| 命令 | 结果 |
| --- | --- |
| `make fmt && git diff --exit-code` | 无差异 |
| `make test`（默认镜像） | 退出码 0 |
| `test-harness.py` / `test-auth.py` / `test-syscalls.py` / `test-tools.py --qemu` | 21 / 1 / 5 / 38 项通过 |
| `test-stage3.py`（单核 / 三核） | 2/2 |
| `test-shell.py`（单核 / 三核） | 14/14 |
| `test-xv6.py dedicated`（单核 / 三核） | 18/18 |
| `test-devlink.py`（单核 / 三核） | 12/12 |
| `test-xv6.py usertests`（单核 / 三核） | `ALL TESTS PASSED`，135.8 s / 136.5 s |
| `test-xv6.py crash`（单核 / 三核） | PASS，9.3 s / 9.1 s |
| `make test-toys CPUS=1` / `CPUS=3` | PASS，约 9.4 s / 8.8 s（每次重建 `fs-toys.img` 与夹具） |
| 默认镜像 `fs.img` | `mkfs` 分配 2875 块（批次 26 为 2874 块，`help` 增加 1 块）；启动后 `df` 为 2878/3600 块（余 722）、inode 73/200；`/help` 58 条且不列出 `toy`，`/help toy` 报 no such command |
| 娱乐镜像 `fs-toys.img` | `mkfs` 分配 2939 块，比 `fs.img` 多 64 块（64 KiB）；启动后 `df` 为 2942/3600 块（余 658）、inode 74/200；`_toy` 文件 64,280 字节（63 块），静态 `.bss` 20,152 字节，水族箱单帧约 1180 字节 |

`test-toys.py` 覆盖：`/toy` 索引与 `selftest`（6 组纯逻辑自检）；fortune 固定 seed 42 快照、0 与 4294967295 边界、非法种子/选项退出 2；postcard 空输入、管道输入、控制字符清洗、45 列折行、9 行截断、恰好 8×38 与多 1 字节、无末尾换行、4095/4096/4097 字节输入不挂起；maze 固定种子地图一致、ANSI 清屏、撞墙不移动、提示与 BFS 解一致、自动解题结果卡（moves/bumps/assisted）、非法动作/双动作/超长行报错后继续、`q` 与 EOF 正常退出；life 静物、周期 2、滑翔机 4 代平移、非法图案与步数、ANSI 帧数；aquarium 默认帧与 ANSI、参数校验、Ctrl-C、Ctrl-Z/fg 恢复；alice 身份下运行、UID 过滤（names 只含 sh/toy）、结束后 `ps` 无残留 toy、`check --stats` 违规 0 且 fd/vma 回到基线。

未执行：Linux CI 的单核/三核矩阵与 macOS CI 构建；推送后以 GitHub Actions 结果为准。

**限制**

- 默认 `fs.img` 不包含 `toy`；只有 `make fs-toys.img` / `make qemu-toys` 才有。`_toy` 不带调试信息，`symbolize.py` 对 `toy` 只能依赖 `.sym` 中的符号地址。
- 全部玩法为 ASCII；随机数只用 xorshift32，仅供娱乐，不提供密码学随机性。
- `postcard` 的可见内容上限是 8 行 × 38 列（304 列）；读满 4096 字节即停止，恰好 4096 字节也显示 `... truncated ...`。
- `aquarium` 的 `psinfo` 与 `sysinfo` 不是原子快照；只显示当前 UID 最多 8 条鱼，名字截断到 8 个可见字符，磁盘增量气泡每帧最多 3 个；帧率不保证实时。
- `maze` 只在内存中保存进度，Ctrl-C 或退出即丢失；提示只给下一步方向与剩余步数；不做时间排名。
- `life` 只有三种固定图案与 40×12 网格，最多 100 步；`--ansi` 2 Hz 重绘不是实时保证。
- 设计 §11 的持久成就与实时街机仍然延后；没有新增系统调用或后台常驻进程。

<a id="functional-fixes-2026-10-05"></a>

### 功能检查修复日志（2026-10-05）

基线：`e79011f`，来自上游 main。依据 README、能力路线图及阶段验证契约，修复功能复查中在单核和三核均复现的四项问题。本次不扩展网络、线程、VFS、共享映射或 swap。

#### 问题与行为变化

| 问题 | 修复后的行为 | 实现及新增验证 |
| --- | --- | --- |
| `top` 按 Ctrl-Z 后没有 Shell 提示符 | 已阻塞的 waitpg 被停止事件唤醒；可继续 jobs/bg/fg | `signal_deliver` 按等待锁序通知父进程；`sigtest` 先确认父进程睡眠再自停；真实终端测试覆盖命令和管道 |
| 连续 1,200 次命令使 Shell RSS 从 84 KiB 增至 276 KiB | 父进程在 fork 后释放解析节点，失败时也释放部分树 | 统一追踪每行分配；`test-shell.py memory` 在同一 Shell 执行 1,200 条有效命令及 100 条无效命令并比较 VSZ/RSS |
| `echo >` 等语法错误直接退回 login | 报告错误后返回同一 Shell，身份、工作目录和作业状态保留 | 解析函数传播错误，不调用 exit；测试缺重定向目标、括号错误、参数超限及部分管道错误 |
| `echo xy >> afile` 覆盖文件前缀 | 创建或追加，原有数据保留 | O_APPEND 在 inode 锁内选择 EOF；Shell 内容检查和六进程独立 fd 的追加压力检查 |

#### 并发与资源约定

- 停止路径不在持 p->lock 时获取 wait_lock。通知与 STOPPED 发布受等待协议保护，父进程不会因“检查后才停止”而永久睡眠。
- 管道阻塞读写在不持管道锁时处理默认停止/继续，恢复后继续未完成的 I/O；其他可投递信号仍经用户陷阱处理，阻塞读可返回 -1、部分写可返回已传输字节数。投递信号也取消已登记但尚未真正睡眠的等待。Shell 的管道/命令序列在等待被信号打断时继续回收已知子进程，不因多次 SIGCONT 提前退出。
- 交接锁时重新检查已到达的 SIGCONT、SIGKILL 或 kill 标志，避免继续/终止唤醒先到却随后再次进入 STOPPED。
- Shell 追踪解析时的全部分配，包含尚未连接到完整语法树的节点。解析失败与 fork 失败释放分配并返回主循环；fork 成功后父进程释放自己的树，子进程继续使用 COW 副本。
- 每行最多 99 字符，解析分配表最多 100 个节点；达到上限或分配失败报告错误。原输入长度、参数数量和作业表上限不增加。
- O_APPEND 是打开文件描述符的属性，dup/fork 共享同一 file 时保留；只影响普通文件写入，不改变读取偏移规则、权限检查或 mmap 语义。
- EOF 选择和 writei 在同一 inode 锁内执行；独立 fd 并发追加不覆盖。大写入仍按日志容量分块，允许在块之间交错，不提供整次大 write 的原子保证。
- 不改变系统调用编号、磁盘结构或 44 个预置程序清单。

#### 开发与测试记录

原版本在两种 CPU 配置均复现四项缺陷；旧 Shell 内存测量为 84 → 276 KiB，`>>` 的错误内容为 `xy\ndef\n`。既有标准测试全部通过，说明仅重复旧测试不能发现这些路径。

新终端测试进一步发现原管道阻塞循环不检查待投递信号，以及 Shell 内部 wait 被 SIGCONT 打断后可能提前结束管道组长。已补齐阻塞管道读/写停止恢复和 Shell 已知子进程等待。

测试开发时也发现宿主脚本时序假设不成立：后台 top 会在提示符之后继续输出；组信号按成员投递，Shell 收到组长停止事件时其他成员可能尚未停止。脚本改为检测本次操作后的提示符，并在有界时间内检查整个组停止，没有降低停止、恢复、退出和后台存活要求。初版脚本失败日志保留在本地 test-results。三核串口可在一行输出尚未结束时插入控制字符回显，因此测试等待完整输出行后再发送终端信号。

新增验证入口：

```sh
python3 tests/test-shell.py --cpus 1
python3 tests/test-shell.py --cpus 3
# 独立复现某一项：--case syntax / memory / append / jobs
```

脚本每项重建 fs.img，不可与同 checkout 的其他 QEMU 测试并发。保存串口、操作记录、CPU 配置、Git 基线、工作区状态及 JSON 汇总。`test-shell.py` 已加入 CI 和 AGENTS.md 的完整验证链。

#### 最终本地验证

宿主为 macOS ARM64，Python 3.12.14、RISC-V GCC 16.2.0、QEMU 11.1.2、clang-format 21.1.8。独立工作树完成构建与测试，原工作区 fs.img 未改动。

| 验证 | CPUS=1 | CPUS=3 |
| --- | --- | --- |
| 宿主错误路径 test-harness | 21 项通过 | 21 项通过 |
| PBKDF2 参考 test-auth | 18 组通过 | 18 组通过 |
| 登录、改密、持久性、无效镜像 | 通过 | 通过 |
| test-shell：语法、内存、追加、作业控制 | 4/4 通过 | 4/4 通过 |
| dedicated（11 个程序） | 11/11 通过 | 11/11 通过 |
| 完整 usertests（非 quick） | ALL TESTS PASSED，135.327 秒 | ALL TESTS PASSED，135.635 秒 |
| crash：日志、孤儿文件、孤儿目录 | 3/3 通过 | 3/3 通过 |

内核与用户程序构建、全树 make fmt（clang-format 21）和 git diff --check 均通过。Shell 内存回归中 VSZ/RSS 均为 84 → 84 KiB；1,200 条有效命令及 100 条无效命令后同一 Shell 仍可使用。最终验证链无失败、无自动重试；标准集合每种 CPU 配置一轮，交互作业控制每种配置覆盖三次命令和三次管道停止/继续/中断。不是连续十轮完整验收。

新增回归在干净原基线单核分别实测失败：syntax 退出登录、memory 为 84 → 276 KiB、append 内容断言失败、jobs 在 Ctrl-Z 后超时。内存回归先单独检查有效命令，再检查错误输入，避免语法失败掩盖内存泄漏。

完整验证命令、退出码与耗时汇总为本地 `test-results/final-validation/results.json`（18 个命令）；原基线失败输出在 `test-results/baseline-regressions/`。最终完整 usertests 汇总分别为 `1791167660684651000-summary.json` 和 `1791167860630437000-summary.json`。串口与工作区元数据由框架保存，不提交构建或测试产物。

未在本机运行 Linux 原生测试或真实硬件验证；本地 QEMU 结果不代替 Linux CI。PR 已配置 Linux 单核/三核（含新增 test-shell）及 macOS 构建，合并前以该 PR 的实际 CI 结果为准。

#### 后续修复：中断时序与 `fg` 接管顺序（同日追加）

基线：`026592a`。main 的 CI 在 `linux (1)` 的 `python3 tests/test-shell.py` 步骤失败，`linux (3)` 与 macOS 通过。`026592a` 相对上一成功的 `f40b73a` 只新增 `README.md` 一行与 `USER_GUIDE.md`，未改动代码，因此失败与本提交内容无关，而是 c69ae87 引入的时序缺陷。

失败机理：`waitpg()` 在组内首个成员变成僵尸即返回，`job_wait()` 随后把终端前台组交还 Shell，而同组其他成员可能仍在退出，于是紧接提示符的一次 `jobs` 仍会列出该组。上文“开发与测试记录”已记录“组信号按成员投递”并为停止路径加了有界轮询，中断路径没有对应处理。另一条路径是同步信号本身不可靠：用例用被测作业的控制台输出判断“`fg` 已生效”，但同一作业被 `bg` 唤醒后的后台运行会产生相同输出，因此 ^C 可能在 Shell 尚未执行 `fg` 时发出——此时 ^C 送交 Shell 自身，并清空尚未读取的 `fg` 命令行。

| 问题 | 修复后的行为 | 实现及验证 |
| --- | --- | --- |
| 中断后只用一次 `jobs` 断言，未等待整组退出 | 在有界时间内等待被测组离开作业表，超时才判失败 | `test-shell.py` 新增 `gone`/`stopped`/`joblist`/`command_async`，与停止路径的既有做法一致 |
| 用被测作业的控制台输出当同步时钟，而 `bg` 唤醒的后台运行会产生同样输出 | 同步期间不保留写控制台的后台作业：循环只做“停止 → `fg` → ^C”，`bg` 语义改为对作业表断言 | `test-shell.py` 拆分用例 |
| `fg` 先 `killpg(SIGCONT)` 再 `tcsetpgrp`，作业可在 Shell 仍是终端前台组时输出 | 先把作业装为终端前台组，再唤醒它 | `user/sh.c` 调整 `fg` 分支顺序 |

复现与验证：在未修改的 `026592a` 上，`CPUS=1 python3 tests/test-shell.py --case jobs` 连续 30 次失败 4 次（约 13%）；修复后的同一命令在 `CPUS=1`、`CPUS=3` 各连续 40 次均无失败。用例分项、`make fmt && git diff --exit-code` 均在本地通过；本地为 macOS，最终以 Linux CI 单核/三核结果为准。

#### 剩余限制

Shell 仍是小型 xv6 风格实现，不提供完整 POSIX 会话、后台终端 SIGTTIN、引号展开或无限长度输入；上述修复未改变这些既有边界。组停止不是所有成员同时切换状态，超出单次日志事务的大追加写入也不是整体原子操作。未进行真实硬件验证。

<a id="integrity-audit"></a>

### 项目完整性审计

日期：2026-10-04。审计基线为远端 `main` 的 `9a4b18c`（已合并阶段四）。范围是仓库可见的本地/远端分支、全部历史 PR、README 与 `docs/`、构建入口、系统调用契约及实际回归；不是对所有可能的内核缺陷作无缺陷保证。

#### 结论与分支归属

阶段一、二、三和阶段四所选虚拟内存方向均有主线代码、用户接口和验收入口。已合并 PR 的 head 与 merge commit 都在基线主线的祖先集合中，7 个已合并 PR 均没有缺失提交。PR #4 是唯一关闭未合并项，其内容不是当前路线图的必要组成部分。

| PR | 来源分支 | 内容 | 基线主线状态 |
| --- | --- | --- | --- |
| [#1](https://github.com/Miusdy/OnyxOS/pull/1) | batch4-observability | RSS、waitx、df、命令索引 | 已合并，head `63c182e` |
| [#2](https://github.com/Miusdy/OnyxOS/pull/2) | batch8-cow-fork | 批次 5–8，含调度、分配器、COW | 已合并，head `d1c0229` |
| [#3](https://github.com/Miusdy/OnyxOS/pull/3) | batch9-fmt-gate | 格式和构建修复 | 已合并，head `0b61fa0` |
| [#4](https://github.com/Miusdy/OnyxOS/pull/4) | batch10-portable-agent-os | 独立 Linux Agent OS 实验 | 关闭未合并，head `21245c8` |
| [#5](https://github.com/Miusdy/OnyxOS/pull/5) | batch11-identity-permissions | 身份与文件系统容量 | 已合并，head `05e9624` |
| [#6](https://github.com/Miusdy/OnyxOS/pull/6) | batch11-identity-permissions | inode 权限及访问检查 | 已合并，head `bda43f3` |
| [#7](https://github.com/Miusdy/OnyxOS/pull/7) | complete-stage3 | 特权边界和口令认证 | 已合并，head `7311917` |
| [#8](https://github.com/Miusdy/OnyxOS/pull/8) | codex/stage4-virtual-memory | 匿名/文件私有映射 | 已合并，head `9a644eb` |

审计开始时现存远端开发分支 `complete-stage3`、`codex/stage4-virtual-memory` 相对于 `origin/main` 的独有提交数均为 0。历史计划中的 `batch6-priority-scheduling`、`batch7-kalloc-debug` 分别对应 `e4053d8`、`d52dce8`，随 #2 进入主线；分支名不再存在不代表代码丢失。已删除且从未产生 PR 或可达提交的分支无法由 GitHub 当前记录恢复，本审计不对不可见历史作推断。

#### 为什么不补合并 #4

1. 该提交的 [README](https://github.com/Miusdy/OnyxOS/blob/21245c846ecf2ba0f9c6114d539f09b88cbe4e03/portable-agent-os/README.md) 明确说明它与根目录 xv6 内核无关，是另一个便携式 Agent 系统想法，暂放同仓库。
2. [技术路线 §7](https://github.com/Miusdy/OnyxOS/blob/21245c846ecf2ba0f9c6114d539f09b88cbe4e03/portable-agent-os/portable-agent-os.md#7-与你现有-hachileios-的关系-) 明确建议两条线并行、不合并：xv6 用于机制学习，Agent OS 基于 Linux 不可变镜像。
3. 当前路线图、Makefile、系统调用表和 CI 均不依赖 Python Agent、Linux/systemd 或该目录。#4 只新增 `portable-agent-os/` 下 21 个文件、6383 行，没有修改 xv6 构建和内核文件。
4. GitHub 时间线显示作者于 2026-10-02 关闭该 PR，没有合并时间，也没有解释关闭原因的评论或 review。因此只能确认“关闭未合并”，不能认定为意外遗漏。

Git `merge-tree --write-tree origin/main 21245c8` 可以无文本冲突地构造合并树。但这只证明目录不冲突，不能证明它属于主线范围、能在 xv6 中运行或已完成 Linux 镜像交付。其原文也明确：镜像未实际构建/启动，mkosi 配置键未验证，未实际运行 agent。

本次不重开或合并 #4，也不把其中的独立实验接入主线。若之后单独推进该方向，需要另定 Linux 镜像、宿主平台、运行时及安全边界验收。

#### #4 的隔离兼容性结果

从准确提交 `21245c846ecf2ba0f9c6114d539f09b88cbe4e03` 导出到临时目录，使用 Python 3.12 与独立虚拟环境中的 PyYAML。测试使用临时状态目录和回环假 provider，没有调用真实模型、安装系统服务或改写宿主系统配置。

| 原始测试 | macOS ARM64 实测 |
| --- | --- |
| `test_cli.py` | 99 项通过、1 项失败：`allowlist allows what is listed` |
| `test_image.py` | 67 项全部通过（临时镜像树/首次启动测试，不等于启动了 Linux 镜像） |
| `test_skeleton.py` | 首项执行前失败，硬编码作者 Windows Python 与源码路径，产生 FileNotFoundError |

白名单失败对应 `test_cli.py:232–236`：规则使用未解析的临时路径，而 `Policy.decide()` 用 `realpath` 后的路径匹配。macOS 的 `/var` 和 `/private/var` 前缀不一致，使应允许的路径被拒绝。`test_skeleton.py:7–8` 的绝对 Windows 路径则不能移植到当前环境。这些问题说明不能引用旧文档的“199 项全过”作为当前兼容性证据；由于 #4 不属于本次主线范围，未在主线导入或重写该独立原型。

#### 本次发现并修复的问题

| 问题 | 触发与修复 | 回归证据 |
| --- | --- | --- |
| 非法信号处理器可使内核 panic | `sigaction(SIGTERM, MAXVA)` 在地址校验前进入 `walk()`；把地址上界检查移到页表查找之前 | 新 `sigtest` 在旧实现实测 `panic: walk`；增加 MAXVA 两侧、负地址、不可执行地址拒绝，验证拒绝后原处理器、fork/wait 仍工作 |
| 最大文件最后半页无法映射 | `MAXFILE=266` 个 1 KiB 块，末页只有 2 KiB；先把 length 向上取整再检查字节上限会误拒绝合法请求 | 新 `mmaptest` 在旧实现实测 `FAIL map complete maximum file`；先校验请求字节范围再取整，覆盖整文件、尾页、尾部零填充和超上限拒绝 |
| README 对共享页重复释放检测过度承诺 | 引用计数只能识别零引用再释放，不能辨认某个持有者多次释放自己的引用 | 修正文档，不把引用计数描述成每个持有者的所有权跟踪 |
| README 的历史行为说明过时 | `top` 实际默认持续刷新，调度不保证固定十轮获选，COW 引用计数表不可直接关闭 | 与 `top.c`、`scheduler()`、`kalloc.c` 对照修正说明 |
| 历史计划与现状易混淆 | 批次 5 的旧容量/结构/工具链描述及批次编号缺口容易被理解成当前缺失 | 新增 `docs/README.md`，标明历史计划时效、#4 独立范围及当前契约入口 |
| 文件映射预加载错误语义含糊 | 冷文件映射缓冲区可在实际 I/O 前因缺页失败而返回 -1 | 保留既有教学接口，明确其与通常短读写结果的区别，不宣称 POSIX 完整兼容 |

#### 接口与交付核对

- 48 个系统调用号互不重复，与 48 个用户汇编桩、分发表及内核实现逐项相符。
- Makefile 中 44 个用户程序均有源码；11 个 dedicated 程序包含身份、权限、信号、COW、mmap 和组合压力测试。
- 当前权限/账户结构、`FSMAGIC=0x10203041`、3200 块文件系统及 16 个 VMA 与阶段记录相符；本次不改变磁盘格式、结构体 ABI 或系统调用编号。
- 已检查 README 与 `docs/` 的本地 Markdown 目标；历史代码示例和固定行号按开发时点保留，不当作当前接口。
- 基线主线的 [GitHub Actions](https://github.com/Miusdy/OnyxOS/actions/runs/37171038743) 已实际完成 Linux 单核、Linux 三核及 macOS 构建并全部成功。

#### 本次验收

本地环境：macOS ARM64、RISC-V GCC 16.2.0、QEMU 11.1.2、Python 3.12.14、clang-format 21.1.8。两个缺陷先在原实现复现失败，再修复；最终验收不使用自动重试隐藏失败。

| 集合 | CPUS=1 | CPUS=3 |
| --- | --- | --- |
| sigtest 连续 10 轮 | 10/10 | 10/10 |
| mmaptest 连续 10 轮（含最大文件） | 10/10 | 10/10 |
| dedicated（11 个程序） | 11/11 | 11/11 |
| 完整 usertests（非 quick） | ALL TESTS PASSED，138.973 秒 | ALL TESTS PASSED，138.902 秒 |
| crash：日志、孤儿文件、孤儿目录 | 全部通过 | 全部通过 |
| 登录、改密、重启持久性和无效镜像 | 全部通过 | 全部通过 |

宿主回归 21 项、18 组 PBKDF2 参考向量、全树 clang-format 21 检查和 `git diff --check` 均通过。最终 QEMU 测试链退出码为 0，测试进程已回收。

复现失败记录为 `1791096541947558000-summary.json`（sigaction）和 `1791096496972299000-summary.json`（mmap）；最终完整 usertests 汇总为 `1791096725877948000-summary.json`（单核）、`1791096870129770000-summary.json`（三核）。记录位于隔离工作树的 `test-results/`，不进入版本控制。

合并校验流程要求修复分支的 Linux 单核/三核及 macOS CI 通过，再合并主线；合并后另核验主线准确提交的完整 CI，不把分支通过等同于合并后通过。远端结果保存在 [GitHub Actions](https://github.com/Miusdy/OnyxOS/actions/workflows/test.yml)，可按本审计对应 PR 与合并提交查询。

#### 合并后复核（2026-10-04）

复核基线为上游 `main` 的 `bfafc0f991b1a79af93ddaea84a86169b3388508`。在初次审计之后，以下三个 PR 已合并；此前的阶段四实现和本次内核修复均包含在该主线中。

| PR | 合并提交 | 结果 |
| --- | --- | --- |
| [#9](https://github.com/Miusdy/OnyxOS/pull/9) | `43319ea` | 信号地址和最大文件映射边界修复、回归用例及审计文档；[合并后 CI](https://github.com/Miusdy/OnyxOS/actions/runs/37184805775) 三项全部成功 |
| [#10](https://github.com/Miusdy/OnyxOS/pull/10) | `2c94116` | 批次说明移入 `docs/batches.md`；与迁移前逐项核对，原正文保留 |
| [#11](https://github.com/Miusdy/OnyxOS/pull/11) | `bfafc0f` | 新增开发环境约定 `AGENTS.md`；未改动内核、用户程序、构建和测试代码 |

截至该基线共 11 个 PR：10 个已合并，#4 关闭未合并，没有待合并 PR。逐项检查已合并 PR 的 head 和 merge commit，全部是当前主线的祖先。

同时通过 GitHub compare 对照上游与 fork `Ella-101/HachileiOS` 的全部现存分支：上游 3 个开发分支、fork 的 `batch4`、`batch6`、`batch7`、`batch8`、`batch9`、`batch11`、`batch12` 及 fork `main`，相对于该基线的 `ahead_by` 均为 0。唯一例外仍是 `batch10-portable-agent-os`，独有 1 个提交 `21245c8`，与上述 #4 判定一致。fork 的旧 `main` 落后不构成主线内容缺失。

主线准确提交 `bfafc0f` 的 [GitHub Actions](https://github.com/Miusdy/OnyxOS/actions/runs/37192830284) 已全部完成并成功：Linux 单核、三核分别通过格式、宿主错误路径、PBKDF2、构建、阶段三认证、11 个专用程序、完整 usertests 和三类崩溃恢复测试；macOS 通过内核与文件系统镜像构建。此结果来自合并后的主线，不是仅引用 PR 分支结果。

文档复核还修正 README 遗留的程序计数：`UPROGS` 实为 44 项，`help` 索引为 43 条，唯一未列入索引的用户程序是 `help` 自身。此次补记与计数修正不改变运行行为或既有测试断言。

#### 批次 18 — 采样剖析与 panic 回溯

目标是回答"时间花在哪个函数"，并把 panic 从一行字符串变成可符号化的现场。本批新增两个 root-only 系统调用、一个用户命令和一个自检程序；不在内核里嵌符号表，符号化交给批 14 的 `tools/symbolize.py`。

**交付**

| 文件 | 内容 |
| --- | --- |
| `kernel/prof.h`（新增） | `struct prof_rec`（24 B）、`PROF_SLOTS=2048`、三个 op 常量、user/kernel 标记 |
| `kernel/prof.c`（新增） | 哈希表、`prof_init`、`prof_sample`、`profctl`、`profdump` |
| `kernel/riscv.h` | 新增 `r_fp()`，读 `s0`，与 `r_sp()`/`r_tp()` 同风格 |
| `kernel/trap.c` | `clockintr()` 中按 tick 采样 `r_sepc()`，复用已读的 `sstatus` 判定模式 |
| `kernel/printk.c` | 新增 `backtrace()`；`panic()` 在打印原因后调用 |
| `kernel/syscall.h`、`syscall.c`、`sysproc.c`、`defs.h`、`main.c` | `SYS_profctl=52`、`SYS_profdump=53`，分发表、实现与初始化 |
| `user/prof.c`（新增） | `start` / `stop` / `clear` / `dump [-n N]` / `run cmd` |
| `user/proftest.c`（新增） | 模式区分、停止后冻结、清空、非法 op |
| `Makefile` | `OBJS` 增加 `$K/prof.o`；`UPROGS` 增加 `_prof`、`_proftest` |
| `user/help.c`、`tests/test-xv6.py`、`README.md` | 帮助条目、`DEDICATED` 增加 `proftest`、命令表与计数（52 个程序） |

**关键取舍**

1. **`profctl` 的 `pid` 参数忽略。** 采样是全局开关，按 pid 过滤放在 `prof dump`。严格"只采样某 pid"会与子进程启动竞态，`trace` 已经用同样办法解决。
2. **条目不存进程名。** 每项因此保持 24 B；`prof run` 本来就知道命令名，代价是 dump 必须在进程退出前做。
3. **`profdump` 分 16 条一批拷贝。** 不持锁跨 `copyout`，与 `trace` 的规则一致；结果是近似快照，单个 count 可能在两批之间增长。
4. **`backtrace` 只在 `panic()` 触发**，不开放手动接口。
5. **栈上界用 `kstack + PGSIZE`**，计划写的是 `2 * PGSIZE`。`KSTACK()` 每进程预留两页，但 `context.sp = kstack + PGSIZE`，真正可用的栈只有一页；`trapframe` 是 `kalloc()` 单独分配的页，不在栈区。用 `2 * PGSIZE` 会把 trapframe 当栈帧读。

**验收结果**

环境：WSL2、QEMU 10.2.1、riscv64-linux-gnu-gcc 15.2.0、Python 3.14.4、clang-format 21.1.8，`CPUS=1`。

| 检查 | 结果 |
| --- | --- |
| `make fmt && git diff --exit-code` | 通过 |
| `make kernel/kernel fs.img` | 通过，`nmeta 47`、`balloc: first 2671`，镜像含 `_prof`、`_proftest` |
| `proftest` | PASS，6.365 s；用户态循环产生 user 样本、`getpid()` 循环产生 kernel 样本；`stop` 后总计数不再变化；`clear` 后为 0；非法 op 返回 -1 |
| `prof run /cputest` | 40 个样本，user 20 / kernel 20，与该程序自身按 tick 记账的 20/20 逐项吻合 |
| `prof run /fslimit 650` | 323 个样本，user 1 / kernel 322；top 为 321 次命中 `0x8000143c` |
| 手工 `prof start` + `ls /`、`ls /etc`、`cat /README`、`ls /home` + `prof stop` | 5 个样本，散在 3 个内核地址 |
| 符号化 | `0x8000143c` → `pop_off`（`spinlock.c:116`）；`0x80004a56` → `usertrap`（`trap.c:70`）；`0x8000ce4` 未逐一还原；用户 `0xE8` → `cputest.c:90`，`0x180E` → `usys.S:72` |
| 临时 panic 构建（不提交） | 4 帧：`panic`（`printk.c:272`）→ `sys_profctl`（符号落在 `sys_profdump:425` 边界）→ `syscall`（`syscall.c:235`）→ `usertrap`（`trap.c:88`）；末行为 `truncated at 0x3fffffffc000`，正好是 `kstack + PGSIZE`，边界校验生效 |

未执行：`CPUS=3` 的 `proftest` 与完整回归（以 PR 的 Linux 单核/三核 CI 为准）。

**限制（机制性，非实现缺陷）**

- **内核态 PC 采样无法定位函数。** 本内核用 Sstc（`w_stimecmp`），定时器是超级态中断，受 `sstatus.SIE` 屏蔽。内核代码在临界区内 `SIE=0`，tick 只能挂起，直到 `pop_off()` 的 `intr_on()` 才被投递，`sepc` 因而指向开中断的下一跳。`fslimit` 的 321/323 落在 `pop_off` 正是因此。内核样本只能说明"有多少时间在内核"，不能回答"在哪个函数"。要拿到函数级内核热点，需改用 machine 模式定时器（`mtimecmp` + `timervec`）在 M 态采 `mepc`，属独立工作量。
- 采样周期是一个 tick（100 ms），5 秒级用例只有约 50 个样本；报告必须给出样本数，样本不足时不能下结论。`cputest` 的用户阶段 20/20 落在同一地址，是该循环批次时长（约 0.1 s）与 tick 周期混叠所致，不代表采样器固定读同一 PC。
- 只采 PC，不采调用栈，无法回答"谁调用的"。
- 表为 2048 × 24 B 固定静态内存（48 KiB），另有 2 KiB 的 used 位；碰撞合并，输出是近似占比。
- 每个用户程序在镜像里约 50 KB（未剥离符号），本批新增两个程序使镜像从 2566 块增至 2671 块，余量约 529 块。
- `prof run` 只统计直接子进程；孙进程 pid 不同，查询时被过滤，需要覆盖整棵进程树时改用 `prof start` / `stop`。

#### 批次 20.1 — `rename` 与 `mv`

目标：给文件系统一个改名手段，并把目录项修改与 inode 链接数放进同一个日志事务。

**交付**

| 文件 | 内容 |
| --- | --- |
| `kernel/sysfile.c` | `rename1()`（锁序、事务、覆盖目标的链接数）与 `sys_rename()` |
| `kernel/syscall.h`、`syscall.c` | `SYS_rename = 54`、分发表 |
| `user/mv.c`（新增） | 两个参数、失败返回 1 |
| `user/renametest.c`（新增） | 含目录别名与已删除工作目录的回归测试 |
| `user/usys.pl`、`user/user.h`、`Makefile`、`user/help.c`、`tests/test-xv6.py`、`README.md` | 桩、原型、登记、帮助条目、`DEDICATED`、命令表与计数（53 个程序） |

**关键取舍**

1. **只支持普通文件。** 目录改名要更新 `..` 并拒绝生成环路，是独立问题；`mv dir1 dir2` 明确失败而不是半途而废。
2. **替换目标。** 两个目录项和被覆盖文件的链接数在同一日志事务内更新。源文件保留原链接数。被覆盖文件的最后一个链接移除后，仍打开的描述符可继续访问，最后一个引用释放时才回收空间。
3. **锁与目录生命周期。** 改名与删除共用睡眠锁，避免父子目录或硬链接导致的交叉等待。同一父目录只锁一次；源或目标若与已锁目录重合，直接拒绝。持有父目录锁时重新检查链接数，避免写入已删除的目录。

**验收结果**

| 检查 | 结果 |
| --- | --- |
| 构建 | `nmeta 47`、`balloc: first 2758`（较上批 +87 块），3200 块余 442 |
| `renametest`（`--cpus 1` / `--cpus 3`） | 7 个场景全部 PASS |
| 手工 | 同目录改名、跨目录改名、覆盖目标后内容为新值、拒绝目录、拒绝不存在的源、`mv` 单参数 usage |
| `make test` | 全链通过：`usertests` 244.8 s、`crash` 7.9 s、`dedicated` 含 `renametest` |
| `check --stats` | `violations=0`、`orphan=0`、`inode_used=71`、`blocks_used=2767` |

**限制**

- 不支持目录改名；
- 未做崩溃注入（`failctl` 属批次 19），只做事务审查、普通回归与重启后文件仍在的验证，不声称"已验证 rename 崩溃路径"；
- 没有粘滞位语义，只按两个目录的写权限判定；
- 名字超过 `DIRSIZ`(14) 仍会被静默截断（既有行为）；

#### 批次 19 — 故障注入与失败路径验证

目标：让分配失败与 `copyout` 失败可以按需、可重复地触发，并用 `check` 验证失败后没有泄漏或半截状态。

**交付**

| 文件 | 内容 |
| --- | --- |
| `kernel/fail.h`、`kernel/fail.c`（新增） | 故障点表、`fail_hit()` 判定、`failctl()` 配置 |
| `kernel/kalloc.c`、`kernel/vm.c` | 两处注入点 |
| `kernel/sysproc.c`、`syscall.h`、`syscall.c`、`main.c`、`defs.h` | `SYS_failctl = 55`、入口、初始化、原型 |
| `user/failtest.c`（新增） | 5 个场景的自检 |
| `user/user.h`、`usys.pl`、`Makefile`、`user/help.c`、`tests/test-xv6.py`、`README.md` | 原型、桩、登记、帮助条目、`DEDICATED`、系统调用表与计数（54 个程序） |

**关键取舍**

1. **只做两个注入点。** 计划列了 5 个，实测与代码审查后只交付 `kalloc` 与 `copyout`：两者都有既有的错误返回契约，调用方已有失败分支。本批未交付 `vmfault` 注入；`sbrklazy` 的首次访问可触发缺页。块 I/O 注入留待后续：`bread()` 返回缓冲区，`bwrite()` 没有返回值，调用链需要先约定如何传递错误。
2. **pid 过滤而不是位标志。** `kalloc` 注入若作用于内核自身，会在无关路径制造随机失败；目标 pid 直接当参数，测试读起来只有一行。
3. **注入点在函数入口。** `copyout` 整次失败，不做"第 N 个字节失败"——后者会让"用户缓冲区被半写"成为常态，掩盖要验证的错误传播。
4. **次数用尽自动关闭。** `times` 递减到 0 即置 `on = 0`，"注入 1 次后第二次成功"本身成为断言，测试无需手工收尾。
5. **关闭时的开销是一处 relaxed load 加一次分支。** 这是本批唯一可能影响全局性能的选择，因此用 `usertests` 耗时对照来验证，而不是靠推断。

**验收结果**

| 检查 | 结果 |
| --- | --- |
| 构建 | `nmeta 47`、`balloc: first 2807`（较上批 +49 块），3200 块余 393 |
| `failtest`（单核 / 三核） | 5 个场景全过，1.231 s / 1.323 s |
| `make test`（`CPUS=1`、`CPUS=3` 各一遍） | 全链通过；`dedicated` 17 项、`devlink` 8 项、`crash` 6.7 s / 7.0 s |
| `usertests` | 244.2 s（单核）/ 244.7 s（三核），上批 244.8 s——注入开关关闭时的开销落在测量误差内 |

**限制**

- 只覆盖 `kalloc` 与 `copyout` 两个点；`vmfault`、`bio_read`、`bio_write` 未纳入，原因见取舍 1。
- 未断言"`copyout` 失败时用户缓冲区是否被半写"：注入点在入口，本批选择整次失败，该场景不在断言范围内。
- `kalloc` 注入可能影响内核自身；测试用 pid 过滤把影响限制在目标子进程，但无法完全排除间接影响（内核在子进程上下文里为其他用途分配内存）。
- 故障注入是开发设施，默认关闭、仅 root 可用，不承诺覆盖所有错误路径。

## 开发计划与候选设计

<a id="batch14-dev-experience-plan"></a>

### 开发环境能力计划（批次 14–20）

> 状态：**计划，尚未实施**。本文只定义范围、接口、验收与批次边界，不代表任何一项已经可用。
> 日期：2026-10-17。
> 基线：`105d33e`（批次 13 合并后的上游 `main`）。
> 依据：当前 [README](../README.md)、[开发文档索引](README.md)、[能力路线图](#minios-roadmap)、[批次实施记录](#batches)、[批次 13 计划](#batch13-plan) 以及 `test-xv6.py`、`test-shell.py`、`Makefile` 的实际行为。
> 环境约定见 §2。本文档本身只新增 `docs/` 下的文件；实施时批次 14 会新增 `tools/` 目录，这是计划内的唯一新目录。不再为每个批次另写计划文档：各批实施记录统一追加到 [批次实施记录](#batches)，最终验收另写 `docs/stage5-validation.md`。

---

#### 1. 目标与判断

OnyxOS 已经完成“机制 + 自检”的基础建设：48 个系统调用、45 个用户程序，COW、mmap、信号、权限、目录边界都有对应的专用测试。当前缺口不在机制数量，而在**开发闭环**：

- 改一个用户程序要重建 `fs.img`、重启 QEMU、重新登录；
- 测试通过串口正则驱动，`test-shell.py` 已出现过约 13% 的时序偶发失败；
- `psinfo`、`freemem`、`fsinfo`、`klog` 都是只读快照，缺少 fd、VMA、锁和系统调用级的诊断；
- 失败统一返回 `-1`，没有 errno，OOM、COW 复制失败、日志提交失败难以主动触发；
- Shell 没有 `$?`、`&&`、`||`、`PATH`、shebang 和 `/etc/rc`，也没有 `mv`。

本计划把已有能力从“自检程序”推进为“开发工具”，只做三件事：

1. **可编程**：宿主机能把客户机当作可自动化的目标，支持热重载和结构化测试。
2. **可诊断**：一次失败能定位到进程、系统调用、路径、函数和内核不变式。
3. **可证伪**：失败路径可以按需注入，并用不变式检查验证回滚是否干净。

##### 1.1 明确不做

- 不做 TCP/IP、用户线程、swap、页面回收、完整 VFS、`/proc`、GUI。
- 不改变现有系统调用编号，不改变磁盘格式；新增调用一律从下一个空闲号追加。
- 不把开发用控制通道、故障注入或调试接口暴露给普通启动路径。
- 不为每个批次创建虚拟环境、conda 环境或独立工具链。
- 不以“命令数量”或“自检程序数量”作为完成标准。

##### 1.2 设计原则

1. **每批独立可用**：每批都能单独构建、单独验收、单独回滚，不依赖后续批次才成立。
2. **默认路径不变**：`make qemu` 的行为、账户、权限、磁盘格式和既有测试不受影响；开发能力由显式目标或 root 操作启用。
3. **先测量再断言**：新增计数器、检查器和性能结论必须有对照或可复现的测量，不把推断写成事实。
4. **失败语义写清楚**：每个新接口必须说明返回什么、失败后留下什么状态、并发下谁负责同步。
5. **不削弱既有断言**：不改 `user/usertests.c` 的既有断言，不通过放宽超时或跳过用例来“通过”。

---

#### 2. 开发环境：一次准备，所有批次复用（硬约束）

本计划的所有批次在每台开发机上共用该机唯一的一套环境；macOS 与 Windows/WSL2 各自准备一次。**新开终端不等于新环境**：只激活已有环境，不创建新的 venv 或 conda 环境。

##### 2.1 平台与环境对照

每台开发机只准备一套环境；macOS 与 Windows/WSL2 的路径和工具链前缀不同，规则相同。当前参考环境如下：

| 组件 | macOS（本机现状） | Windows（WSL2） | 用途 |
| --- | --- | --- | --- |
| 宿主 | macOS ARM64 | Windows 10/11 + WSL2，Ubuntu 24.04 LTS | 本地开发 |
| Shell | 终端中的 bash/zsh | WSL 内 bash；不在 PowerShell/CMD 中构建 | 所有命令 |
| Python | 3.12.15（`onyxos`） | 3.12.x（`onyxos`；Ubuntu 24.04 系统 Python 也可） | 测试与宿主工具 |
| clang-format | 21.1.8（`onyxos`） | 21.1.8（同一 `onyxos`） | `make fmt` |
| RISC-V GCC | `riscv64-elf-gcc` 16.2.0（Homebrew） | `riscv64-linux-gnu-gcc`（Ubuntu 包） | 内核与用户程序 |
| RISC-V binutils | `riscv64-elf-addr2line` 等 | `riscv64-linux-gnu-addr2line` 等 | 符号化 |
| QEMU | `qemu-system-riscv64` 11.1.2 | `qemu-system-riscv64` ≥ 7.2（Ubuntu 24.04 通常为 8.2） | 客户机运行 |
| Git | 仓库内 Git | WSL 内 Git，不使用 Windows Git 操作本仓库 | 版本管理 |

最低版本以 [AGENTS.md](../AGENTS.md) 为准；上表是当前参考值，不是硬编码的版本承诺。

进入任一平台的仓库根后，只激活已有环境并自检：

```sh
conda activate onyxos
python3 -c 'import sys; print(sys.executable); print(sys.version)'
clang-format --version
qemu-system-riscv64 --version
```

macOS 再核对：

```sh
riscv64-elf-gcc --version
```

Windows/WSL2 再核对：

```sh
riscv64-linux-gnu-gcc --version
uname -a          # 必须显示 Linux，而不是 Windows
```

非交互脚本或 CI 风格调用使用：

```sh
conda run -n onyxos python3 tests/test-harness.py
```

每台开发机只准备一次；之后每个批次、每个新窗口只重复激活与版本自检，不重复安装。macOS 本机已有 `onyxos` 环境；Windows 开发者按 §2.2 在 WSL2 内一次性建立同名环境。若环境漂移，先按 `AGENTS.md` 修好这台机器上的这一套环境，不在批次内新建替代环境。

##### 2.2 Windows 开发者：统一在 WSL2 内

`AGENTS.md` 已规定 Windows 使用 WSL2；本节把一次性准备、仓库位置、换行和工具链差异写具体。同一台机器固定使用一个 WSL2 发行版（Ubuntu-24.04）和一套 `onyxos`，不要在不同发行版之间切换构建。Windows 端不要求在 PowerShell 或 CMD 里直接构建。Git、Python、编译器、QEMU、测试和宿主工具全部在 WSL2 内执行；不混用 Windows 可执行文件。

###### 2.2.1 一次性准备（每台机器只做一次）

1. 用管理员 PowerShell 安装 WSL2 与 Ubuntu 24.04：

   ```powershell
   wsl --install -d Ubuntu-24.04
   wsl --set-default-version 2
   ```

   之后统一从 Windows Terminal 进入 WSL 终端；后续所有命令都在 WSL 内执行。

2. 在 WSL 内安装基础依赖：

   ```sh
   sudo apt update
   sudo apt install -y build-essential git make perl bc \
     gcc-riscv64-linux-gnu binutils-riscv64-linux-gnu qemu-system-misc
   ```

   `qemu-system-misc` 在 Ubuntu 24.04 提供 `qemu-system-riscv64`；如果发行版把它拆到别的包，安装提供该命令的包即可，最终以 `qemu-system-riscv64 --version` 为准。

3. 一次性准备 Python 3.12 与 clang-format 21。推荐沿用项目的 `onyxos` 环境：

   ```sh
   conda create -n onyxos python=3.12 -y
   conda activate onyxos
   python -m pip install clang-format==21.1.8
   ```

   如果该 pip 包在你的镜像中不可用，使用 LLVM 21.1.8 官方构建中的 `clang-format` 二进制固定到 PATH，版本仍须为 21.x。

   如果团队在 WSL 内已经有同名的 `onyxos` 环境，直接激活并核对版本，不要重建。若已有满足版本要求的固定环境（不必叫 `onyxos`），直接复用并在团队内统一，不要为本计划再建第二套。WSL 内没有 conda 时，先一次性安装 Miniconda/Miniforge；也可以使用 Ubuntu 24.04 的系统 Python 3.12，但必须把 clang-format 21 固定到 PATH 上。不要用 Windows 侧的 Python，也不要为了装 clang-format 在系统 Python 里绕过 PEP 668，更不要为每个批次新建环境。

4. 核对版本：

   ```sh
   uname -a
   python3 --version                  # 3.12.x
   clang-format --version             # 21.x，不能是 Ubuntu 自带的 18.x
   qemu-system-riscv64 --version      # >= 7.2
   riscv64-linux-gnu-gcc --version
   cc --version
   ```

   `cc` 必须来自 `build-essential` 并支持 `-shared -fPIC`（`test-auth.py` 需要）；`gcc` 用于构建 `mkfs`。

以上是每台 Windows 开发机唯一允许安装系统包和创建 `onyxos` 的时点；之后进入任何批次都只激活环境，不重复安装或重建。

###### 2.2.2 仓库位置、换行与编辑器

- 仓库放在 WSL 的 Linux 文件系统中，例如 `~/src/OnyxOS`；不要放在 `/mnt/c/...`。DrvFs 上 Git 的可执行位、大小写、文件锁和 I/O 性能都不可靠，DevLink 需要的 UNIX 域套接字也应在 WSL 内使用。
- 在 WSL 内 `git clone`，不要在 Windows 侧用 Git 克隆后再从 WSL 访问；已有的 `/mnt/c` 克隆建议在 WSL 内重新 clone，不要试图在 Windows 侧“修好换行”。
- 进入仓库后设置：

  ```sh
  git config --local core.autocrlf false
  git config --local core.eol lf
  ```

- 编辑器使用 VS Code 的 Remote - WSL，或任何明确设置为 LF 的编辑器；不要让 Windows 工具把 `.c`、`.h`、`.md`、`.py` 改成 CRLF。
- 提交前执行 `git diff --check`；若出现 CRLF 或行尾空白，先修正，不要带着跨平台换行差异提交。

###### 2.2.3 工具链与命令差异

- `Makefile` 会自动探测 `riscv64-linux-gnu-`；若没有探测到，显式执行 `make TOOLPREFIX=riscv64-linux-gnu-`。
- `tools/symbolize.py` 和 `test-tools.py` 必须按 `TOOLPREFIX`、`riscv64-elf-`、`riscv64-linux-gnu-` 探测工具前缀；不能把 macOS 的 `riscv64-elf-` 写死。
- QEMU 在 WSL 内以 `-nographic` 运行，退出用 `Ctrl-A` 后按 `x`；宿主工具也在 WSL 内运行，不要用 Windows Python 去连 WSL 里的 UNIX socket。
- DevLink 的 `onyxctl.py`、`onyxfs.py`、`symbolize.py` 都在 WSL 内执行；Windows 侧的 Python 不参与构建、测试或 socket 连接。
- WSL2 的 KVM 是可选加速项：`/dev/kvm` 可用时可以更快，但所有测试必须在纯 TCG 下也能通过，不把 KVM 作为前置条件。
- `onyxfs put` 依赖的 `fcntl` 文件锁和原子替换按 Linux 语义实现；只在 WSL ext4 上验证，不在 `/mnt/c` 上承诺。

###### 2.2.4 验证与提交

Windows/WSL2 属于 Linux 环境，必须按 §2.5 跑完整的单核/三核验证链，不能只跑构建。没有 KVM 时 QEMU 走 TCG，测试可能比 macOS 慢；超时先测基线并确认不是环境问题，不要为此放宽断言或全局超时。PR 和提交说明中注明平台为 `Windows 11 + WSL2 Ubuntu 24.04`，并如实记录未执行项。Windows 本地通过同样不能代替 Linux CI；合并前以 PR 的 Linux 矩阵为准。

##### 2.3 批次内禁止事项

首次准备（§2.1/§2.2）完成后，以下操作在每个批次、每个新窗口中**禁止**：

- `python3 -m venv ...`、`uv venv`、`virtualenv`；
- `conda create`、`conda env create`、为单个批次新建环境；
- `pip install`、`conda install` 安装本计划所需依赖；
- 在仓库内生成 `.venv/`、`venv/`、`environment.yml` 或 `requirements.txt`；
- 安装第二套 RISC-V 工具链或第二个 QEMU。

新增的宿主工具只使用 Python 标准库。若确实需要第三方库，必须先单独评审并更新 `AGENTS.md`，不能夹在某个批次里顺手安装。

##### 2.4 工作区与并发

- 所有批次在同一个 checkout 上从最新 `main` 建分支；不复制仓库来“顺便新建环境”。
- 需要隔离验收时可以使用 `git worktree`，但 Python、格式化器、GCC、QEMU 仍共用 `onyxos` 和现有 PATH。
- 同一 checkout 的 QEMU 测试串行执行；`test-xv6.py`、`test-shell.py`、`test-stage3.py` 不得并发。
- 测试会重建 `fs.img`。需要保留的镜像先按 [USER_GUIDE](../USER_GUIDE.md) 第 13 节备份。
- `test-results/`、`fs.img`、`kernel/kernel`、`.venv/` 等不提交。

##### 2.5 每批的验证入口

所有批次至少执行：

```sh
make fmt && git diff --exit-code
make kernel/kernel fs.img
python3 tests/test-harness.py
python3 tests/test-auth.py
```

涉及内核、调度、内存、信号、页表的批次还必须执行：

```sh
python3 tests/test-stage3.py --cpus 1
python3 tests/test-stage3.py --cpus 3
python3 tests/test-xv6.py dedicated --cpus 1
python3 tests/test-xv6.py dedicated --cpus 3
python3 tests/test-xv6.py usertests --cpus 1
python3 tests/test-xv6.py usertests --cpus 3
python3 tests/test-xv6.py crash --cpus 1
python3 tests/test-xv6.py crash --cpus 3
python3 tests/test-shell.py --cpus 1
python3 tests/test-shell.py --cpus 3
```

只改宿主工具、文档或纯用户态脚本的批次，可以只跑对应宿主测试、构建和一次 QEMU 冒烟；但合并前仍需以 PR 的 Linux 单核/三核 CI 为准。macOS 构建通过或 Windows/WSL2 本地通过都不能代替 Linux CI 的完整回归。

##### 2.6 每批开始与结束

开始（每个批次、每个新窗口相同）：

1. `conda activate onyxos`，确认 `python3` 是 3.12.x；不创建新环境。
2. 从最新 `main` 建批次分支；不复制 checkout 来“顺便新建环境”。
3. 先跑一次基线 `make kernel/kernel fs.img`，确认环境本身可构建。Windows/WSL2 还要先确认 `uname -a` 显示 Linux。

结束：

1. 按 §2.5 跑本批适用验证链，记录实际命令、CPU 配置、耗时和未执行项。
2. `make fmt && git diff --exit-code`、`git diff --check` 通过。
3. 提交说明包含问题、行为变化、测试结果、仍有限制；不提交构建产物和 `test-results/`。
4. 在 `docs/batches.md` 追加本批实施记录，更新本批涉及的 README/用户指南。

---

#### 3. 现状依据

| 缺口 | 现有证据 | 直接后果 |
| --- | --- | --- |
| 开发闭环依赖串口 | `test-xv6.py` 的 `wait_shell()` 等待 `login:`、`Password:`、`$` 三段提示；`QEMU(True)` 每个用例重建 `fs.img` | 改一个程序要重启；测试靠正则和超时同步 |
| 串口测试有时序脆弱性 | [功能修复日志](#functional-fixes-2026-10-05) 记录 `test-shell.py --case jobs` 在 `CPUS=1` 连续 30 次失败 4 次（约 13%） | 偶发失败难以区分“真 bug”和“脚本时序” |
| 观测是只读快照 | `psinfo` 只有进程级字段；`klog` 是全局环形；`panic` 只打印一个字符串 | 无法回答“哪个 fd/VMA/系统调用/路径出错” |
| 失败不可区分 | `README.md` 明确三类资源耗尽都只返回 `-1`；[批次 7](#batches) 说明双重释放只能靠代码审查；[批次 13](#batch13-plan) 说明目录读失败会 panic | 错误路径缺少可重复的负向用例 |
| Shell 不是开发环境 | [USER_GUIDE](../USER_GUIDE.md) 第 8.7 节说明没有 `mv`；命令要写 `/ls`；没有 `$?`、`&&`、`||`、shebang、`/etc/rc` | 无法写启动脚本和条件命令 |
| 可复用的底座已存在 | `Makefile` 已带 `-fno-omit-frame-pointer`，并生成 `kernel.sym` / `user/*.sym`；`testrun` 已输出机器可读退出码；`klog` 已有 seq 游标；virtio-mmio 还有空槽 | 新能力可以复用现有骨架，不需要推翻重来 |

---

#### 4. 批次总览

| 批次 | 主题 | 主要交付 | 新增系统调用 | 依赖 | 退出条件 | 风险 |
| --- | --- | --- | --- | --- | --- | --- |
| 14 | 宿主工具 | `tools/onyxfs.py`、`tools/symbolize.py`、`test-tools.py` | 无 | 无 | 能离线检查镜像、符号化地址；一次 QEMU 冒烟 | 低 |
| 15 | 系统调用飞行记录器 | 全局 trace 环、`trace` 命令、panic 转储 | `tracectl`、`traceread` | 14 | `tracetest` 通过；权限与路径可见 | 低–中 |
| 16 | 内核不变式检查 | `check` 命令、镜像/进程/VMA/fd 审计 | `check` | 14、15 | 干净镜像返回 0；坏镜像/坏状态能报出 | 中 |
| 17 | DevLink | virtio-serial 驱动、`/dev/agent`、`onyxctl`、`make dev`、热重载 | 无（复用 `read`/`write`） | 14 | 同一 QEMU 会话内 `put` + `exec` 新程序 | 中–高 |
| 18 | 采样剖析与 panic 回溯 | `prof`、符号化、`backtrace()` | `profctl`、`profdump` | 14 | `fslimit` 热符号可解释；panic 有回溯 | 中 |
| 19 | 故障注入 | `failctl`、`failtest`、按 pid 注入 | `failctl` | 16 | OOM/COW/copyout 注入后 `check` 干净 | 中 |
| 20 | Shell 与文件系统可用性 | `rename`/`mv`、`nanosleep`/`sleep`、`$?`/`&&`/`||`、shebang、`/etc/rc` | `rename`、`nanosleep` | 无 | 能跑启动脚本和条件命令；既有 shell 测试通过 | 中 |

顺序说明：先做 14 建立工具底座；15/16 让失败可定位；17 的收益最大但技术风险也最高，放在有诊断能力之后；18/19 依赖符号化与 `check`；20 相对独立，可最后做，也可以在 17 之前先做 20.1 作为快速收益。

如果资源只够先做三批，**14 + 15 + 17** 已能形成“检查镜像 → 追踪失败 → 热重载运行”的最小闭环；16、18、19、20 都可以在不改变前三批接口的前提下追加。

系统调用编号不预先写死。实施时从当前 `kernel/syscall.h` 的下一个空闲号开始按批追加，禁止重排既有编号；每批在 `kernel/syscall.h`、`kernel/syscall.c`、`kernel/defs.h`、`user/user.h`、`user/usys.pl` 五处同步登记，并用编译期断言或宿主测试防止漏项。

---

#### 5. 批次 14 — 宿主工具与符号化

##### 5.1 目标

在不改内核的前提下，让 `fs.img` 和地址成为可直接检查、可直接操作的开发产物。这一批也为 15/16/18 提供符号化和镜像构造工具。

##### 5.2 交付物

- 新增 `tools/onyxfs.py`：
  - `ls`、`cat`、`stat`：只读浏览镜像；
  - `fsck`：检查 superblock、位图、inode、目录项、`nlink`、`. ` / `..`、越界地址；
  - `put`：把宿主文件写入镜像，仅允许“干净镜像”（日志未提交事务为 0），先写临时副本，`fsync` 后用 `os.replace` 原子替换；
  - `--json`：给后续脚本和测试使用的稳定输出。
- 新增 `tools/symbolize.py`：
  - 输入 `0x...`、`文件名:地址` 或 stdin，调用 `<prefix>addr2line -f -C -e <elf>`；
  - 工具前缀按 `TOOLPREFIX`、`riscv64-elf-`、`riscv64-linux-gnu-` 依次探测，macOS、WSL2 与 Linux CI 共用同一脚本；
  - 内核默认 `kernel/kernel`，用户程序默认 `user/_<name>`；
  - 找不到 `addr2line` 时给出可执行的诊断，不静默返回空。
- 新增 `test-tools.py`：
  - 用标准库 `unittest`；
  - 用 `mkfs/mkfs` 在临时目录构造镜像，覆盖正常读取、坏 magic、截断镜像、脏日志、`put` 前后一致性；
  - 用 `nm` 找一个已知符号，验证 `symbolize.py` 输出；`nm` 同样按上面的工具前缀探测；
  - `--qemu` 额外跑一次真实客户机冒烟：`put` 一个文本文件，启动 QEMU，`cat` 回读。
- 不改 `kernel/`、`user/`、`mkfs/`，不改磁盘格式。

##### 5.3 接口与约束

布局常量以 `kernel/fs.h`、`kernel/param.h`、`mkfs/mkfs.c` 和镜像 superblock 为唯一来源：`FSMAGIC`、`BSIZE`、`NDIRECT`、`DIRSIZ` 直接从共享头解析，`NINODES`/`FSSIZE` 从 `mkfs` 与 `param.h` 读取，运行时以 superblock 的 `size`/`ninodes` 为准；`NINDIRECT`、`MAXFILE`、`IPB`、`BPB` 按头文件中的同一公式计算。不在 Python 里硬编码数字；解析失败时明确报错，不“猜一个默认值”。`test-tools.py` 用 `mkfs` 生成的真实镜像交叉校验这些推导。

`onyxfs put` 的限制：

- 只支持普通文件，不支持目录、设备节点和硬链接；
- 单文件不超过 `MAXFILE * BSIZE`；
- 镜像必须没有未提交日志事务；约定先退出 QEMU 再写入。`put` 用临时副本 + 原子替换，运行中的 QEMU 持有旧 inode，不会把新镜像写坏，但它之后的写入不会进入新镜像；工具可选检测 `fs.img.lock`，检测不到时不承诺并发写安全；
- 失败时保留原镜像，不留下半写状态。

##### 5.4 验收

```sh
make mkfs/mkfs kernel/kernel fs.img
python3 tests/test-tools.py
python3 tools/onyxfs.py fsck fs.img
python3 tools/onyxfs.py ls fs.img
python3 tools/symbolize.py --kernel "$(riscv64-elf-nm kernel/kernel | awk '$3 == "panic" {print "0x" $1; exit}')"
python3 tests/test-tools.py --qemu
```

WSL2/Linux 上把示例中的 `riscv64-elf-nm` 换成 `riscv64-linux-gnu-nm`；`symbolize.py` 本身会按前缀探测，示例只是先取一个已知符号地址。

通过标准：

- `fsck` 对干净镜像返回 0；对人为改坏的副本返回非 0，并指出具体 inode/块；
- `put` 后重新 `fsck` 为 0，启动 QEMU 能读到新文件，原文件不受影响；
- 脏日志镜像上 `put` 明确拒绝；
- `symbolize.py` 能把 `panic`、`syscall` 等已知符号的地址还原为函数名；
- 现有 `make qemu`、`test-harness.py` 不受影响。

##### 5.5 风险与边界

- 宿主直接改镜像有损坏风险：用临时副本 + 原子替换 + `fsck` 兜底；脏镜像不在宿主重放日志。
- 布局常量解析依赖 C 头文件格式；`test-tools.py` 必须覆盖“解析失败即报错”，而不是静默使用旧值。
- 工具不替代 `mkfs`；正常构建仍走 `make fs.img`，`onyxfs put` 只用于开发和调试。

---

#### 6. 批次 15 — `trace` 系统调用飞行记录器

##### 6.1 目标

在系统调用边界记录“谁、什么时候、调用了什么、参数是什么、返回什么”，并在 panic 时保留现场。它解决的是没有 errno、失败只有一个 `-1` 的问题。

##### 6.2 接口

新增共享头 `kernel/trace.h`：

```c
struct trace_entry {
  uint64 tick;
  uint64 ret;
  uint64 args[3];
  int pid;
  int ppid;
  ushort uid;
  ushort syscall;
  uchar mode;    /* user / kernel */
  uchar flags;   /* enter / exit */
  uint32 seq;    /* 写入序号，读者校验是否被覆盖 */
  char path[32]; /* 仅路径类调用，失败则清零 */
};

int tracectl(int op, int pid);                 /* op: OFF / ON / CLEAR */
int traceread(struct trace_entry *buf, int max, uint64 *lost);
```

- `tracectl` 对 pid 的权限与 `signal` 一致：root 或同 UID；`pid=0` 表示只控制调用者。`ON` 设置目标进程的 `trace` 标志，fork 继承、exec 保留；`OFF` 清除；`CLEAR` 清空全局环，仅 root 可用。
- `traceread` 读取全局环，返回条目数，并通过 `lost` 回填因回绕而丢失的条目数；不持有锁跨 `copyout`。每个条目带 uid，普通调用者只能拿到自己 uid 的条目，root 可读全部；这样全局环不会把其他用户的路径泄露给普通用户。
- 记录点在 `kernel/syscall.c` 的入口和返回处；只记录 `trace` 标志为真的进程，未开启时没有写入。入口记 enter + 参数 + 路径，返回记 exit + 返回值。
- 环使用与 `klog` 相同的无锁发布方式：写者写条目后 release 发布索引，读者 acquire 读取；环回绕时由新条目覆盖旧条目，并计数 `lost`。每个条目带 `seq`，写者在写入前后更新序号，读者校验前后一致，遇到正在覆盖的条目就跳过；panic 路径允许输出不完整。
- 记录路径类调用时，用有界 `copyinstr` 最多取 31 字节；失败就把 `path` 清零，不影响系统调用本身。

`trace` 用户程序：

```sh
trace /permtest
trace -f /mixstress        # 包含子进程
trace -p 12                # 附着到已存在进程（需要权限）
trace -e open,chmod /permtest
```

输出格式固定为 `pid ppid syscall(args) = ret`，路径以引号显示；`-o file` 写入文件，便于宿主分析。系统调用名来自新增的共享表，内核与用户程序共用，避免两边各抄一份。

##### 6.3 panic 转储

在 `panic()` 打印完原因后，追加当前进程最后 32 条 trace（如果当前进程的 trace 标志为真且环已启用）。panic 路径只读环、不加锁、不分配内存；如果环正在被覆盖，允许输出不完整，并在末尾标记 `trace: partial`。

##### 6.4 验收

新增 `user/tracetest.c`，加入 `DEDICATED`：

1. 子进程 `open("/no/such/file")` 失败，父进程读环，断言存在 `open` 且 `ret == -1`、路径包含 `/no/such/file`；
2. `fork` 后子进程的 syscall 带正确 `ppid`；
3. `trace -f` 能覆盖孙进程；
4. 关闭 trace 后，环不再增长；
5. 非 root 读取其他 UID 的环返回 -1；
6. 记录 1,000 次以上系统调用，环回绕后仍能返回最近条目，`lost` 单调增加。

panic 转储无法在不触发停机的情况下放进 CI：用一次临时 `panic("trace test")` 的本地构建验证并记录在批次实施记录中，不把故意 panic 的用例加入常规回归。

##### 6.5 风险与边界

- 环是静态内存：1,024 条 × 约 96 字节 ≈ 96 KiB。若实测影响内存镜像，改为 `tracectl` 时按页分配，panic 时若未分配就跳过转储。
- 路径拷贝会增加系统调用开销，但只在 `trace_on` 时发生；关闭时每 syscall 只多一次分支。
- trace 不是可靠审计日志：环会覆盖，panic 输出允许部分丢失；不要把它当安全审计或持久化日志。

---

#### 7. 批次 16 — `check` 内核不变式检查

##### 7.1 目标

把“测试没打印 FAIL”提升为“已知内核不变式没有被破坏”。它检查的是内核自身的账目和引用关系，不修复、不修改状态。

##### 7.2 接口

```c
int check(char *buf, int max);   /* 返回 0 表示未发现违规；-1 表示检查本身失败 */
```

- root-only；`buf` 以文本报告输出，包含 `violations=N` 和计数摘要；
- `check` 用户程序打印报告；`check --stats` 只打印计数，便于宿主做前后差值；
- 报告写入固定大小的内核缓冲区，`copyout` 在锁外执行。

##### 7.3 第一批检查项

| 类别 | 检查 |
| --- | --- |
| 进程 | `state` 合法；pid 在范围内；parent 指针有效；同一 pid 不重复 |
| VMA | `start < end`；数量 ≤ `NVMA`；区域不重叠；地址在允许区间；文件引用非空 |
| fd | `ofile` 引用计数 > 0；类型合法；fd 索引 < `NOFILE` |
| inode | 类型合法；`nlink` 与目录项计数一致；块地址在数据区内；`.`/`..` 存在且正确 |
| 文件系统 | 位图与 `fs_nused_blocks`/`fs_nused_inodes` 一致；`sb.size`/`sb.nblocks` 自洽；日志头合法 |
| 分配器 | `kmem.nfree` 与空闲链表长度一致；`pages_live` 与守恒式一致 |

第一批不做全页表物理页引用审计：它成本高，且需要处理跨核并发；把“页表叶子与 `page_state` 引用计数逐页对照”留作 16.2 的可选扩展，先保证进程/VMA/fd/inode/位图这五类能稳定工作。

> 实施状态：16.2 已于批次 26.1 实施（`check_pagetables()` 与 `check --share`），逐页规则与内核私有页放行边界见[批次 26 记录](#batches)。

`nlink == 0` 但仍在 inode 表中的孤儿是崩溃恢复的合法中间态：`check` 在报告里列出它，但不计为违规；只有 `nlink > 0` 且与目录项计数不一致时才计为违规。

##### 7.4 并发与语义

`check` 是**诊断快照，不是原子快照**。系统空闲时结果最可靠；在 `dedicated` 中每次只运行一个用例，天然接近空闲。实现时必须：

- 每次只持有一个进程的 `p->lock`，释放后再处理下一个；
- 不持 inode 锁跨目录扫描；按 inode 号顺序逐个加锁；
- 不持任何锁跨 `copyout`；
- 发现不一致时继续扫描，最多记录 16 条，避免第一条就返回导致信息不足；
- 明确写出“检查期间状态可能变化，因此报告是 best-effort”。

##### 7.5 验收

新增 `user/check.c`，先作为独立 `DEDICATED` 用例；稳定后再在 `test-xv6.py` 增加 `--check` 选项，在指定专用用例成功路径末尾附加 `testrun check`，默认关闭，避免新检查器自身的假阳性影响既有 CI。

1. 全新镜像：`check` 返回 0，`violations=0`；
2. 在同一个 QEMU 会话里先跑 `fslimit 650`、`mixstress`、`cowtest`，再跑 `check`：返回 0，fd/VMA/inode 计数回到基线；
3. 用批次 14 的 `onyxfs` 库函数在临时副本上改一个 inode 的 `nlink`，启动后 `check` 必须报出该 inode；
4. 构造一个位图计数不符的镜像，启动后 `check` 必须报出；
5. 对越界块地址等“读目录阶段就会失败”的损坏，若现有实现先 panic，则记录为已知限制，不在本批承诺 `check` 能救回无法读取的镜像；
6. `check --stats` 在 `mixstress` 前后对比，不出现 fd、VMA、inode 的单调增长；
7. 单核/三核各跑一次；`check` 单次耗时目标 < 1 秒。

##### 7.6 风险与边界

- `check` 可能因为并发变化产生假阳性：报告必须带“best-effort”说明，测试只在空闲/单用例环境断言 `violations=0`。
- 全量 inode/目录扫描会变慢：默认镜像只有 200 个 inode，可接受；若未来增大 `NINODES`，需要分页或采样。
- `check` 不修复任何东西；修复仍走 `mkfs`/正常文件操作，避免在诊断路径引入写风险。

---

#### 8. 批次 17 — DevLink：宿主与客户机的控制通道

##### 8.1 目标

把客户机从“只能手敲的串口终端”变成“可被宿主机脚本驱动的目标”。这一批的验收不是“多了一个命令”，而是**同一个 QEMU 会话内改程序、传程序、运行程序，不重启、不重建镜像**。

##### 8.2 分步交付

这一批技术风险最高，拆成四个可独立验收的子步，任何一步失败都不阻塞 14–16：

###### 17.1 设备探针

- 在第二个 virtio-mmio 槽（QEMU virt 布局为 `0x10002000`、IRQ 2）探测 virtio console/serial，设备 ID 3、version 2；
- 只打印设备 ID、队列数和特性位，不做协议；
- 新增 `make dev` 目标，QEMU 参数追加 `-chardev socket,...`、`-device virtio-serial-device,bus=virtio-mmio-bus.1`、`-device virtserialport,...`；
- 普通 `make qemu` 不加载该设备。

验收：`make dev` 启动后内核打印探针结果；`make qemu` 行为完全不变。

###### 17.2 `/dev/agent` 字符设备

- 新增 `kernel/virtio_console.c`，实现 RX/TX 两个队列，不启用 multiport；若 QEMU 强制 multiport，再补控制队列；在 `plic.c` 使能 IRQ 2；
- 在 `devsw[]` 注册 `AGENT` 主设备号，提供 `agentread`/`agentwrite`；用 `sleep`/`wakeup` 处理空/满；
- `init` 在启动时创建 `/dev` 目录（已存在则忽略），执行 `mknod("/dev/agent", AGENT, 0)` 和 `chmod("/dev/agent", 0600)`；节点已存在时忽略 `mknod` 失败，`chmod` 每次执行。随后 fork/exec `agent`；设备不存在时 `agent` 打开 `/dev/agent` 失败并退出，节点本身和登录流程不受影响；
- 新增 `user/agent.c`，先实现回显：收到一帧原样返回。

验收：`onyxctl ping` 能在 100 ms 内收到 `pong`；拔掉 `make dev` 的 virtio-serial 参数后，`agent` 退出且普通启动不受影响。

###### 17.3 协议与 `onyxctl`

新增 `tools/onyxctl.py`，只使用标准库：

| 操作 | 语义 |
| --- | --- |
| `ping` | 探活，返回协议版本 |
| `exec` | 执行命令，返回退出码、stdout、stderr、耗时 |
| `put` | 上传文件到客户机路径，设置权限 |
| `get` | 下载文件并校验长度/摘要 |
| `stat` | 查大小、类型、权限 |
| `klog` | 按 seq 游标增量拉内核日志 |

帧格式：`magic` + `type` + `flags` + `length` + `request id`，单帧上限 4 KiB，支持分片；宿主侧每个请求有超时和重试上限，失败时打印请求 id 和已收字节数，不无限等待。

`exec` 请求携带 argv 数组，不做 shell 解析：agent 先按原样 `exec`，失败后尝试 `/<name>`，与后续 Shell 的默认命令查找保持一致；引号、管道和变量展开由调用者自己拆分，agent 不实现。

`exec` 第一版把 stdout/stderr 重定向到客户机临时文件（agent 启动时创建 `/tmp`），退出后回传并删除临时文件；这样实现简单，且足以支撑测试。流式输出作为 17.3 的可选扩展，不能阻塞本批验收。

> 实施状态：流式输出已于批次 26.2 实施为 `exec-stream` 请求（类型 7）与分块响应（类型 8|0x80），默认 `exec` 路径不变；合并流、32 KiB 上限与不重试边界见[批次 26 记录](#batches)。

验收：`onyxctl exec "testrun cowtest"` 返回 0；`put` 一个文本文件后 `get` 回来逐字节一致；`stat`、`klog` 正常；非 root 无法直接打开 `/dev/agent`。

###### 17.4 热重载

新增 `make dev-reload` 或 `onyxctl watch`：

1. 监听 `user/*.c` 的修改时间；
2. `make _<name>`；
3. `put` 到 `/tmp/<name>.<pid>`；
4. `exec` 该二进制；
5. 失败时保留客户机日志和宿主构建输出。

验收：修改 `user/echo.c` 的一行输出，保存后在同一个 QEMU 会话里看到新输出；从保存到输出 < 2 秒；不重启 QEMU、不重建 `fs.img`。

##### 8.3 测试与 CI

新增 `test-devlink.py`：

- 启动 `make dev`，使用临时 socket 路径；
- 等待 agent 就绪，执行 `ping`；
- `exec testrun cowtest`，断言退出码和 `cowtest: OK`；
- `put`/`get` 一个随机内容文件，比较 SHA-256；
- `exec` 一个刚构建的 `_echo`，验证热重载路径；
- 结束时杀掉 QEMU 进程组，断言没有遗留进程。

`test-devlink.py` 作为一个独立的 CI 步骤（Linux 1/3 都跑；macOS 仍只构建；Windows/WSL2 本地按 Linux 链跑，不新增 Windows CI）。它不得替换或削弱现有串口测试：`test-shell.py` 继续走真实终端语义，`test-xv6.py` 保留串口路径，DevLink 是新增路径。

##### 8.4 安全边界

- 只有 `make dev` 加载 virtio-serial 设备；普通 `make qemu` 没有设备，`agent` 自然退出。
- `/dev/agent` 仅 root 可读写；socket 文件权限 0600，位于临时目录或 `test-results/`，测试结束删除。
- agent 不接受网络连接，不做认证协议；它的安全边界是“宿主本地 socket + root 客户机进程”。文档必须写明这是开发接口，不是生产远程管理通道。
- 不在 agent 中实现任意内核内存读写；所有文件操作仍走现有权限检查。

##### 8.5 风险与回退

- **最大风险**是 virtio-serial 的特性协商和队列初始化。17.1 先只验证设备可见；若控制队列/多端口在时间盒内无法稳定，退化为单端口、只做 `exec`/`put`，把 `get`/`stat` 延后，不阻塞 18–20。
- 若设备方案整体不可行，不改用“串口多路复用”伪装控制通道；宁可把 17 标记为未完成，也不把不可靠的时序通道引入测试主链。
- 不允许为了 DevLink 修改既有 48 个系统调用的语义，也不允许把开发设备默认暴露给普通启动。

---

#### 9. 批次 18 — 采样剖析与 panic 回溯

##### 9.1 目标

回答“时间花在哪个函数”，并把 panic 从“一行字符串”变成可符号化的现场。

##### 9.2 `prof`

- 新增 `kernel/prof.c` / `kernel/prof.h`：固定大小哈希表（建议 2,048 或 4,096 项），记录 `pc`、`pid`、`count`；
- 在 `clockintr()` 中采样 `r_sepc()`；`sstatus.SPP` 区分用户态/内核态；
- `profctl(op, pid)` 控制开始/停止/清空；`profdump(buf, max)` 返回条目；两者仅 root 可用，避免跨用户采样成为侧信道；
- `prof` 用户程序支持 `prof run cmd`、`prof start`、`prof stop`、`prof dump`；
- 输出只给地址和计数，符号化由批次 14 的 `tools/symbolize.py` 完成。

采样口径：默认每 100 ms tick 一次，长用例足够；短用例需要更细粒度时，再单独增加采样定时器，不在本批承诺。哈希碰撞允许合并，报告必须写“近似采样”，不声称精确调用计数。

> 实施状态：更细粒度采样已于批次 26.3 实施为 `PROF_RATE`（100–100000 us，0 恢复 100 ms）：早于 tick 的定时器中断只采样，不推进 `ticks`/CPU 时间/调度；报告给出样本数并在少于 10 个样本时提示不足以判断。详见[批次 26 记录](#batches)。

##### 9.3 panic 回溯

- 在 `printk.c` 增加 `backtrace()`：从当前 `s0` 帧指针沿内核栈回溯，打印 `pc`、`ra`、`sp`，限制最大帧数（如 32）；
- `Makefile` 已有 `-fno-omit-frame-pointer`，不需要改编译选项；
- 每帧校验栈地址在 `[kstack, kstack + 2*PGSIZE)` 内、地址对齐、单调向高地址；异常时停止并打印 `backtrace: truncated`；`myproc() == 0` 或栈范围未知时只打印原始 `pc`/`ra`/`sp` 并停止；
- `panic()` 在打印原因后调用 `backtrace()`，再由宿主用 `symbolize.py` 还原函数名；
- 不在内核里嵌入符号表，避免增大镜像。

##### 9.4 验收

1. `prof run /fslimit 650` 的 top 符号集中在 `dirlookup`、`writei`、`bmap` 等目录/文件路径，能解释批次 13 的 O(n²) 推断；
2. `prof run /cputest` 能区分用户态自旋与内核态系统调用；
3. 关闭 prof 时，`clockintr()` 只多一次全局标志判断；
4. 用一次临时 `panic("backtrace test")` 构建验证：输出至少包含 `panic`、调用者和 3 帧以上；该验证记录在批次实施记录中，不进入 CI；
5. `symbolize.py --kernel <panic 地址>` 能还原到函数名。

##### 9.5 风险与边界

- 采样只有 PC，没有调用栈；不能替代 gdb，也不能给出精确的每函数耗时。
- 100 ms 采样对 5 秒级用例偏粗；报告必须给出样本数，样本太少时明确写“不足以判断”。
- 帧指针回溯在 panic 现场可能被破坏；允许截断，不把不完整回溯当成错误。

---

#### 10. 批次 19 — 故障注入与失败路径验证

##### 10.1 目标

让 OOM、COW 复制失败、`copyout` 失败、mmap 缺页失败等路径可以按需、可重复地触发，并用批次 16 的 `check` 验证失败后没有泄漏或半截状态。

##### 10.2 接口

```c
int failctl(const char *name, int skip, int times, int flags);
```

- root-only；`name` 为故障点名；`skip` 表示前 N 次放行；`times` 表示注入次数；`flags` 可带 pid 过滤；
- 默认关闭；配置由自旋锁保护，热路径只读一个全局 `fail_active`，关闭时开销为一次分支；
- 第一批故障点：`kalloc`、`mmap_fault`、`copyout`、`bio_read`、`bio_write`；
- `writei`、`dirlink`、`log_commit` 作为第二批，只有在失败语义已经写清楚、且不会把文件系统置于未定义状态时才加入；

> 实施状态：批次 26.4 加入 `writei`、`dirlink`、`log_commit`（`NFAIL=5`）。`writei`/`dirlink` 在修改状态前返回 -1，`failtest` 用 `kcheck()` 验证回滚后零违规；`writei` 对 `unlink` 与 `rename` 中把目录项写入当作不可失败的调用方会触发内核 panic，已如实列为已知限制。`log_commit` 在 `commit()` 写入任何块前返回失败，事务保留在 `log.lh` 中并由下一次 FS 操作、需要空间的 `begin_op()` 或 `sync()` 重试提交；重试前崩溃会整笔丢失该事务并回到旧状态。详见[批次 26 记录](#batches)。
- 注入失败返回调用点原本的错误值（通常是 0 或 -1），不额外 panic；是否 panic 由调用点决定。

##### 10.3 `failtest`

新增 `user/failtest.c`，按场景组织：

| 场景 | 注入 | 断言 |
| --- | --- | --- |
| mmap 缺页 OOM | `mmap_fault` | 进程以非 0 退出；`mem_free` 回到基线；无残留 VMA |
| COW 复制失败 | `kalloc` + 子进程写共享页 | 父进程数据不变；共享页计数回到基线 |
| `copyout` 失败 | `copyout` | 系统调用返回 -1；不留下半写用户缓冲区（或按已写字节数返回） |
| 块读取失败 | `bio_read` | 上层返回 -1；不 panic、不破坏缓存 |
| 块写入失败 | `bio_write` | 按既有日志语义处理；若当前实现会 panic，记录为已知限制，不强行断言“干净” |

每个场景结束后：父进程关闭注入、调用 `check`、比较 `mem_free`/`fsinfo` 基线、回收子进程。`failtest` 加入 `DEDICATED`，单核/三核都跑。

##### 10.4 验收

1. `failctl` 非 root 调用返回 -1；
2. 注入次数用尽后自动关闭，后续系统调用恢复正常；
3. `failtest` 在单核/三核通过，且没有 panic、僵尸或泄漏；
4. 关闭所有故障点后，完整 `usertests`/`crash` 继续通过；
5. 在批次实施记录中列出“能让内核 panic 的注入点”，不把它们伪装成已处理。

##### 10.5 风险与边界

- 故障注入是开发设施，不是产品功能；默认关闭，只允许 root，且不承诺覆盖所有错误路径。
- `kalloc` 注入可能影响内核自身；用 pid 过滤把注入限制在目标子进程，测试框架自身不参与注入。
- 日志/目录写入的部分失败语义可能不干净；如果实测会 panic，就记录为发现的问题，另开批次修复，不在本批放宽断言。

---

#### 11. 批次 20 — Shell 与文件系统可用性

##### 11.1 目标

让 OnyxOS 内部可以写启动脚本、条件命令和简单的文件维护流程，而不是每条命令都手敲绝对路径。

##### 11.2 `rename` 与 `mv`（20.1）

新增 `rename(old, new)` 系统调用和 `mv` 用户程序：

- 仅支持同一文件系统内的普通文件；目录重命名明确返回 -1，文档写明限制；
- 目标存在时替换目标文件；源不存在、父目录无写权限、跨目录越权均失败；
- 目录项更新与 `nlink` 调整在同一个日志事务内完成，崩溃恢复后要么旧名字存在，要么新名字存在；
- 不改变磁盘格式。

验收：`mv a b` 后 `a` 不存在、`b` 内容不变；目标已存在时被替换；无权限时返回 -1。崩溃一致性优先复用“提交后立即停止 QEMU”的方式验证；如果本批没有新增 `rename` 崩溃注入用例，就在批次记录里写明“只做了日志事务审查与普通回归，未实测 rename 崩溃路径”，不把未测写成已验证。

##### 11.3 `nanosleep` 与命令查找（20.2）

- 新增 `nanosleep(ticks)`（或 `sleep(ticks)`），按现有 tick 睡眠，不依赖 RTC；用户态提供 `sleep` 命令，参数以秒为单位并按 100 ms/tick 换算，不足 1 tick 按 1 tick 处理；
- Shell 在执行不含 `/` 的命令时，先按原样尝试，再尝试 `/<name>`；保留显式路径优先；
- 不引入完整 `PATH` 环境变量，避免在 20 批同时改 `exec` ABI。

验收：`sleep 1` 返回；`ls` 不再必须写 `/ls`；`/ls` 仍然可用；现有脚本和测试不受影响。

##### 11.4 Shell 条件、`$?`、shebang 与 `/etc/rc`（20.3）

- Shell 增加 `$?`、`&&`、`||`；优先级为 `;`/`&` 最低，`&&`/`||` 次之，`|` 最高；
- `exec` 识别 `#!`：读取脚本首行，拆出解释器和可选参数，构造新的 argv 后执行解释器；限制解释器路径长度和参数数量；
- `init` 在启动 `login` 前执行 `/etc/rc`（存在时）；失败不阻塞登录，只打印错误；
- `mkfs` 生成一个最小 `/etc/rc`（例如创建 `/tmp` 和默认目录），并设置 root 所有、不可被普通用户修改；agent 由 `init` 启动，不在 `/etc/rc` 里重复启动；
- 不实现 `export`、`$VAR` 展开、引号、通配符和完整 POSIX 会话；这些留给后续独立批次。

验收（新增到 `test-shell.py`）：

1. `false && echo bad` 不输出 `bad`；`false || echo ok` 输出 `ok`；
2. `$?` 在成功/失败后分别是 0/非 0；
3. `sh /test.sh` 能通过 shebang 运行，脚本参数正确；
4. `/etc/rc` 在登录前执行，且普通用户不能改写；
5. 既有语法、内存、追加、作业控制用例全部通过；
6. `make fmt`、`git diff --check` 通过。

##### 11.5 风险与边界

- Shell 解析器改动容易回归：20.3 单独提交，先加测试再接解析；不改变 99 字符输入上限和 100 个解析节点上限。
- `rename` 只做普通文件，避免目录 `..` 更新和跨目录环路；目录重命名另开批次。
- `#!` 是 `exec` 的新分支，必须限制递归（解释器自身也是脚本时拒绝）和参数长度，避免栈/缓冲区越界。

---

#### 12. 跨批次验收矩阵

| 批次 | 宿主测试 | 构建 | dedicated 1/3 | usertests 1/3 | crash 1/3 | test-shell 1/3 | 新增入口 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 14 | `test-tools.py` | 必跑 | 可选冒烟 | — | — | — | `test-tools.py --qemu` |
| 15 | — | 必跑 | 必跑 | 必跑 | 必跑 | 必跑 | `tracetest` |
| 16 | — | 必跑 | 必跑 | 必跑 | 必跑 | 必跑 | `check` |
| 17 | `test-devlink.py` | 必跑 | 必跑 | 必跑 | 必跑 | 必跑 | DevLink 冒烟 |
| 18 | `test-tools.py` | 必跑 | 必跑 | 必跑 | 必跑 | 必跑 | `proftest` |
| 19 | — | 必跑 | 必跑 | 必跑 | 必跑 | 必跑 | `failtest` |
| 20 | `test-tools.py` | 必跑 | 必跑 | 必跑 | 必跑 | 必跑 | shell 新用例 |

说明：

- “必跑”指该批合并前至少执行一次；涉及并发/内存/信号/页表的批次按 §2.5 的完整链执行。
- 每批新增的专用测试必须能在单核/三核各跑一遍；不允许只在一个 CPU 配置下通过就合并。
- 新增用例的单例耗时目标 < 120 秒；`dedicated` 总时长目标 < 150 秒（批次 13 后约 103 秒）。超过时先优化用例，不直接放宽超时。
- 不修改 `user/usertests.c` 的既有断言；不为新功能降低任何旧测试的标准。

---

#### 13. CI 与时间预算

- `.github/workflows/test.yml` 的 Linux 矩阵继续使用 `CPUS=1`/`3`；macOS 仍只验证构建；Windows 开发者不新增 Windows CI，统一在 WSL2 内按 Linux 链验证。
- 批次 14 的 `test-tools.py` 在 `make mkfs/mkfs` 之后运行，不需要 QEMU；`--qemu` 冒烟可放在 Linux 单核 job。
- 批次 17 的 `test-devlink.py` 作为独立步骤，放在 `dedicated` 之后；失败时上传 socket 日志和 QEMU 串口输出。
- 批次 18/19 的新用例加入 `DEDICATED`，单例超时沿用 120 秒；`failtest` 若接近上限，拆成 `failtest kalloc` / `failtest io` 两个子场景，不提高全局超时。
- 每个批次在 PR 中记录 `dedicated` 各用例秒数，和批次 13 的基线（`fslimit` 约 57–63 秒）对照；新增开销必须可见。

---

#### 14. 文档、分支与提交

##### 14.1 分支

每批从最新 `main` 建独立分支，命名沿用现有约定：

```text
batch14-host-tools
batch15-trace
batch16-check
batch17-devlink
batch18-prof
batch19-failpoints
batch20-shell-fs
```

一个分支只处理一个批次；不把多个批次混在一个 PR。跨批次的公共头文件或工具改动，放在最先需要它的批次里，后续批次复用。

##### 14.2 提交说明

每个提交说明包含：**问题、行为变化、测试结果、仍有限制**。没有行为变化或限制时明确写“无”。涉及接口/磁盘/权限的批次必须同步文档。

##### 14.3 每批完成后更新

- `README.md`：新增命令、系统调用、已知限制；
- `docs/batches.md`：追加该批的设计、改动、取舍和验收结果；
- `docs/README.md`：如新增独立文档，补索引；
- `USER_GUIDE.md`：涉及 `mv`、`sleep`、`ls` 默认查找、`/etc/rc` 的用户可见行为；
- `Makefile` 的 `UPROGS`、`user/help.c` 的命令索引和镜像容量：新增用户程序必须同步登记，`mkfs` 后确认 `fs.img` 未超预算；不把调大 `FSSIZE` 当作默认手段；
- `docs/minios-roadmap.md`：在批次 14 启动时增加“开发环境能力”方向，批次 20 完成后更新状态；
- 计划结束时新增 `docs/stage5-validation.md`，记录环境、命令、单核/三核结果、未执行项和剩余限制。

##### 14.4 不提交

`fs.img`、`kernel/kernel`、`test-results/`、`test-xv6.out`、`.venv/`、`.DS_Store`、`.vscode/`、个人绝对路径和任何环境文件。

---

#### 15. 风险与回退

| 风险 | 影响 | 应对 |
| --- | --- | --- |
| DevLink 的 virtio-serial 协商失败 | 批次 17 阻塞 | 17.1 先做设备探针；失败则只保留控制通道的最小 `exec`，文件传输延后；不把不可靠通道接入主测试链 |
| trace/prof 静态内存过大 | 内核镜像/内存变化 | 先按 1,024 条/2,048 桶估算；必要时改为 `tracectl`/`profctl` 时按页分配 |
| `check` 在并发下假阳性 | 测试不稳定 | 明确 best-effort；只在空闲/单用例环境断言零违规；报告带时间与进程数 |
| failpoint 注入打挂内核 | 调试设施变成故障源 | 默认关闭、root-only、pid 过滤；先做 `kalloc`/`copyout`/`mmap_fault`，日志写入点后置 |
| Shell 解析器回归 | 既有作业控制/语法测试失败 | 20.3 单独提交；先写测试再改解析；不改既有上限 |
| 宿主工具写坏镜像 | 丢失镜像内容 | 临时副本 + 原子替换 + `fsck`；脏镜像拒绝写入；测试先备份 |
| CI 时间超限 | PR 无法合并 | 新用例单例 < 120 秒；dedicated 目标 < 150 秒；超时先拆用例 |
| 每批重复建环境 | 环境漂移、浪费时间 | 本文 §2 的硬约束；只用 `onyxos`，不新建 venv/conda env |

回退原则：每批只新增接口和开发设施，默认路径不变；若某批失败，回退该批分支即可，不影响已完成批次。任何需要改既有 48 个系统调用语义的方案都退回重新设计。

---

#### 16. 完成定义

本计划完成需同时满足：

1. 批次 14–20 全部合并，且每批有独立 PR、CI 结果和批次实施记录；
2. `make qemu` 的默认启动、账户、权限、磁盘格式和既有测试不变；
3. `make dev` + `onyxctl` 能在同一 QEMU 会话内完成“改程序 → 传程序 → 运行”，不重建 `fs.img`；
4. `trace` 能定位一次权限失败的系统调用和路径；`check` 在干净镜像上返回 0；`prof` 能给出可符号化的热点；`failtest` 能注入并验证至少三类失败；
5. Shell 能执行 `/etc/rc`、`&&`/`||`/`$?` 和 shebang 脚本，`mv` 可用；
6. 单核/三核的 `dedicated`、`usertests`、`crash`、`test-shell` 和宿主测试全部通过，未放宽既有断言；
7. `docs/stage5-validation.md` 记录环境、命令、结果、未执行项和剩余限制；
8. 全程只使用每台开发机已有的 `onyxos` 环境（macOS 本机或 Windows/WSL2），没有为任何批次新建虚拟环境。

最小演示链（批次 14、15、17 完成后即可执行）：

```sh
make dev
python3 tools/onyxctl.py ping
python3 tools/onyxctl.py put user/_echo /tmp/echo
python3 tools/onyxctl.py exec "/tmp/echo hello"
python3 tools/onyxctl.py exec "/trace /tmp/echo hello"
```

以上为计划文本。实施从批次 14 开始；每批开始前只需激活已有环境并从最新 `main` 建分支；Windows 开发者在 WSL2 内完成全部命令。

<a id="basic-functions-design"></a>

### 基础功能完善设计

> 状态：设计提案。A、B、C、D 已分别由批次 21–24 实施（见[批次实施记录](#batches)）；实施中的差异以各批记录为准。
> 日期：2026-11-02。扫描基线：本地 HEAD `105d33e` 及当前工作区文档。
> 最新计划：[开发环境能力计划（批次 14–20）](#batch14-dev-experience-plan)，日期 2026-10-17，已合并；后续批次见[未完成部分实施计划](next-plan.md)。
> 本文补充基础使用体验，不重新分配批次编号；与原计划有差异的建议必须在对应实施批次中同步定稿。没有查询远端计划或重新验证历史 CI。

#### 1. 扫描结论与范围

已核对项目 README、路线图、批次 13/14–20 计划、构建和 CI 入口，以及 Shell、用户命令、文件系统调用、进程等待、日志和权限相关代码。现有 COW、信号、身份权限、私有 mmap 与容量边界已有实现和专项测试；近期更适合补齐“定位目录 → 创建与复制文件 → 执行命令 → 判断成败”的使用流程。

| 现状与源码依据 | 使用上的缺口 | 建议 |
| --- | --- | --- |
| [mkdir](../user/mkdir.c)、[rm](../user/rm.c) 操作失败后 break，最终 `exit(0)`；[ls](../user/ls.c) 错误未汇总到退出码 | 脚本无法可靠判断失败 | A：命令退出状态与输出错误处理 |
| [sh](../user/sh.c) 的 EXEC 失败和 PIPE 分支最终可落入 `exit(0)`；管道 `wait(0)` 丢弃状态 | 原计划的 `$?`、`&&`、`||` 缺少可靠底座 | A：Shell 状态传播，作为 20.3 前置 |
| [用户接口](../user/user.h) 有 chdir，没有 getcwd；镜像没有 pwd | 切换目录后无法查询实际位置 | B：受限但明确的用户态 pwd |
| [open/create](../kernel/sysfile.c) 可创建、截断和追加，但没有排他创建；镜像没有 cp | 不能可靠实现“目标存在就拒绝”的复制 | C：O_EXCL 与最小 cp |
| [create](../kernel/sysfile.c) 固定文件 0644、目录 0755 | 共享目录中的新文件无法由进程预先限制权限 | D：兼容现状的 umask |
| 最新计划已安排 rename、脚本和启动配置 | 锁序、失败回滚、脚本入口及超时仍需细化 | E：批次 20 实施前补充契约 |

A–D 均不依赖 DevLink、trace 或 VFS。优先做 A；B 可独立交付；C、D 各用一个功能分支。E 随批次 20 落地，不另造重复实现。不在本轮扩展网络、线程、swap、目录重命名、动态账户或完整 POSIX Shell。

#### 2. 开发环境

##### 2.1 项目要求

环境要求以 [AGENTS.md](../AGENTS.md) 为准；沿用已经可用的工具环境，不为每个功能创建 venv/conda 环境。最新计划中的 `onyxos` 是可复用的环境约定，不把个人路径或环境管理器写入构建代码。

| 项目 | 要求 |
| --- | --- |
| 目标系统 | RISC-V 64 位，`rv64gc`，QEMU `virt`；默认 128 MiB，验收分别用 1/3 hart |
| Linux | 本机 Linux 工具链；仓库、Python、QEMU 与测试在同一环境 |
| macOS | Xcode Command Line Tools 提供宿主编译器；配合 RISC-V 交叉工具链。当前 macOS CI 只验证构建 |
| Windows | WSL2 Linux 内完成 Git、构建及测试，推荐仓库位于 Linux 文件系统；不混用 Windows Python/QEMU |
| 交叉编译器 | 支持 rv64gc 的 GCC + binutils；常见前缀 `riscv64-elf-`、`riscv64-linux-gnu-`，必要时显式设置 `TOOLPREFIX` |
| QEMU | `qemu-system-riscv64` ≥ 7.2；不要求 KVM |
| Python | 最低 3.11，推荐 3.12；宿主测试仅依赖标准库 |
| 格式化 | clang-format 21.x，必要时通过 `CLANG_FORMAT` 指定已安装工具 |
| 宿主工具 | `gcc`、`cc`（支持 `-shared -fPIC`）、GNU make、Git、Perl、bc 和 POSIX 基础工具 |
| 文件约定 | UTF-8、LF；不提交镜像、测试输出、个人路径或本地环境文件 |

##### 2.2 本次终端实测与限制

以下是 2026-11-02 当前终端命令输出，并非复用旧计划中的版本表：

| 项目 | 本次结果 |
| --- | --- |
| 平台 | Darwin arm64，zsh |
| Python | 3.14.6，满足最低版本，但不是推荐的 3.12；本次未验证测试兼容性 |
| RISC-V GCC | `riscv64-elf-gcc` 16.2.0 |
| QEMU | 11.1.2 |
| GNU make | 3.81 |
| 宿主 cc | Apple clang 21.0.0 |
| clang-format | 当前 PATH 找不到；不等于机器未安装，也不等于 `cc` 可替代它 |

本次只做源码扫描和文档检查，不安装依赖、不重建镜像。代码实施前应激活已有合规环境并重新核对，特别是 clang-format 21.x；binutils、Perl、bc 和宿主共享库编译能力仍需做构建前检查。

```sh
command -v python3
python3 -c 'import sys; print(sys.executable); print(sys.version)'
qemu-system-riscv64 --version
clang-format --version
make --version
cc --version
# 根据实际平台选择对应前缀，不要求两套工具链同时存在。
riscv64-elf-gcc --version
riscv64-elf-ld --version
```

#### 3. A：可信的命令退出状态（优先级 P0）

##### 3.1 用户态命令契约

- 成功返回 0，操作或 I/O 失败返回 1，用法错误返回 2；诊断统一写 fd 2，正常数据写 fd 1。
- `mkdir`、`rm` 保留当前遇错停止的行为，但必须返回非 0；已成功处理的前序参数不回滚。
- `ls` 保留逐路径处理，任一打开、stat、目录读取失败都记录总体失败，处理完返回非 0。区分 EOF、负值和不完整目录项，不把损坏或 I/O 错误当正常结束。
- 增加用户库 `writeall(fd, buf, n)`：循环处理短写；返回 0 表示全部写完，遇到负值或无进展的零写返回 -1，不对错误无限重试。失败可能已输出前缀，不承诺回滚。
- 先在 `echo`、`cat` 和后续 `cp` 使用。`ls` 等依赖 void `printf` 的输出失败传播需要增加返回状态的输出辅助接口，不能仅修复输入错误后就宣称所有输出错误已覆盖。
- 增加最小 `true`、`false` 命令作为条件命令的稳定测试输入；登记到 UPROGS/help 并测量镜像增量。

##### 3.2 Shell 状态传播

在 20.3 引入语法前先建立内部执行结果：正常退出码原样传递，exec 失败统一为 127，重定向或 fork/pipe 失败为 1。当前没有 errno，不能可靠区分“找不到命令”和“无执行权限”，不伪造 126/127 的完整 POSIX 区分。

- 管道以最右命令状态为结果，但必须回收所有子进程；保存子进程 PID，用 wait 返回的 PID 关联状态，不能假设回收顺序。嵌套管道的右子树也按此规则传播。
- `;` 返回最后实际执行命令的结果；`&&`、`||` 同优先级且左结合，按上一项结果短路。
- `$?` 在执行节点运行前展开，而非整行一次性展开，否则 `false; echo $?` 会读取旧状态。仅支持原计划的 `$?`，不顺带实现环境变量。
- 父 Shell 中执行 `cd`、`umask` 等改变 Shell 状态的内建命令；条件列表也须作用于当前 Shell。管道、后台和括号子 Shell 中的内建只影响对应子进程。
- [kwaitpg](../kernel/proc.c) 用 `-2` 报告停止，停止不算完成；保留作业记录，`fg` 后再收集最终结果。后台通知不覆盖上一条前台命令状态，后台启动成功返回 0。
- 当前信号退出状态不保证携带信号编号；负的终止结果在 Shell 映射为非 0，不声称支持 `128+signal`。本批不改 wait/waitpg ABI。

验收：用现有 `testrun` 先测缺失路径、权限拒绝、磁盘满的真实退出码；待语法实现后覆盖 `false && echo bad`、`false || echo ok`、`false; echo $?`、左右管道成败组合、`cd` 位于条件列表、Ctrl-Z/fg、Ctrl-C 和后台完成通知。沿用真实终端 `test-shell.py`，不能只检查是否打印错误。

#### 4. B：目录定位 pwd（优先级 P1）

第一版只增加 `pwd` 用户程序，不增加内核 getcwd，也不让 Shell 自己维护可能过期的字符串路径。

算法：以 `.` 的 `(dev, ino)` 为起点，逐层打开父目录、扫描其目录项，找到指向当前 inode 的名字；用父/子身份相等识别根目录，逆序拼接绝对路径。全程不调用 chdir，只保存有界路径和常数个 fd；每层处理后关闭不再使用的 fd。

约束与错误语义：

- 使用 `DIRSIZ`、`MAXPATH`，不硬编码 14/128；复制目录项名字时显式补 NUL。路径或工作缓冲区不足返回 1，不输出截断路径。
- 当前目录已 unlink、父目录不可读、扫描找不到对应项、读错误或遍历无进展均失败；输出说明无法解析目录，而非虚构 `/`。
- 目录可搜索但不可读时，chdir 可能成功而用户态 pwd 失败。这是第一版明确限制；需要只凭搜索权限工作的 getcwd 时另开内核设计。
- 不承诺并发命名空间修改下的原子快照；必要的身份复核不一致时直接失败，不无限重试。未来支持目录 rename 后重新评估。

验收：根目录、alice/bob 家目录、嵌套与 `..`、14 字节名字、接近路径上限、不可读父目录、已删除工作目录；重复运行后 fd/内存不持续增长。确认 pwd 不改变调用者工作目录。

#### 5. C：排他创建与最小复制 cp（优先级 P1）

##### 5.1 O_EXCL

在 [fcntl.h](../kernel/fcntl.h) 新增不冲突的 `O_EXCL` 位，只有与 `O_CREATE` 组合才有效；单独使用返回 -1。既有 open 标志行为保持不变。

在 `create` 持有父 inode 锁时完成“查找名字 → 拒绝已存在 → 创建”判定；给 create 增加明确参数或专用入口，不用用户态 `stat` 后 `open` 代替原子检查。任何已有普通文件、目录、设备或硬链接都拒绝，包括长名字经现有截断规则形成的别名。两进程竞争同名创建只能有一个成功。

排他创建不承诺整个 open 失败无副作用：现有路径可能在 inode 创建后因 fd/file 耗尽而失败并留下空文件。本批须测试并说明这一行为；如要改变它，需要把资源预留及释放纳入独立回滚审查，不能隐含改变既有 open 契约。

##### 5.2 cp 命令

第一版 `cp SOURCE DEST` 只复制普通文件，DEST 必须不存在；不支持覆盖、递归、目录目标推断、权限保留或时间戳。

1. 打开并 fstat 源文件，拒绝目录和设备。
2. 用 `O_WRONLY | O_CREATE | O_EXCL` 打开目标，失败不触碰已有目标。
3. 固定大小缓冲循环 read/writeall，完成后关闭两个 fd；不一次分配整个文件。
4. 失败返回 1，并说明目标可能保留不完整内容。不要在共享目录里盲目 unlink 目标路径：并发替换后可能删掉其他进程的文件。

目标按调用者身份和创建策略生成，默认不复制执行位。源文件并发修改时不提供快照；大文件跨多个日志事务，不承诺断电后完整复制，也不把 `sync()` 描述为复制原子性。需要覆盖与原子发布时，另以临时文件 + 已验收 rename 设计第二版。

验收：空文件、多块文件、二进制逐字节一致；已存在目标及源的硬链接别名不被修改；权限拒绝、inode/块/fd 耗尽、短写、同名并发创建；失败后关闭 fd，允许保留的目标必须可读取/删除。结合 `fslimit` 的容量边界，不调大 FSSIZE 来回避失败。

#### 6. D：进程级创建权限 umask（优先级 P1）

新增 `int umask(int mask)`，成功返回旧掩码，负数或超出 `0777` 的输入返回 -1 且不改变状态。系统调用号在实施时从空闲号追加，不与批次 14–20 预先争用编号。

为 `struct proc` 增加掩码字段：初始为 0，fork 继承、exec 保留、进程槽回收时清零。新普通文件为 `0644 & ~mask`，新目录为 `0755 & ~mask`；保持现有默认值，不能直接改成 POSIX 的 `0666 & ~mask`。设备节点的初始权限暂不受影响，仍按现有 root 创建契约处理。

只在新 inode 的模式初始化时应用；打开已有文件、chmod、mkfs 预置文件不受影响。root 创建文件也受自己掩码约束，不能先公开创建再 chmod，以免出现权限窗口。

Shell 内建 `umask` 显示当前值，`umask OCTAL` 设置值；严格检查八进制输入。独立外部程序不能改变父 Shell 掩码。默认登录策略本批仍为 0；需要登录默认 077 时另行改变并验证用户文档和测试。

验收：0/022/077/0777、非法值状态不变；fork/exec 继承与兄弟进程隔离；文件和目录各自的模式；对已有文件无影响；受限身份创建后另一用户访问被拒，chmod 仍按既有权限生效。注意 mask=0777 下 create 后的 open 可能因现有权限检查而失败，留下 mode=0 的 inode；必须覆盖并记录，不默认为“成功拿到可写 fd”。

#### 7. E：原批次 20 需要细化的设计

##### 7.1 rename 的事务与锁序

保留原计划“只支持同文件系统普通文件”的范围，补充以下合并门槛：

- 相同路径或源/目标已指向同一 inode，验证路径和权限后成功且不改链接数；拒绝目录、设备、`.`、`..` 及无法解析的父目录。
- 校验两侧父目录搜索/写权限和存活状态；目标文件自身是否可写不是替换权限依据。已打开的旧目标 fd 继续引用旧 inode，最后引用释放后才回收。
- 源目录项删除、目标插入/替换和链接数调整必须在同一日志事务；“包在 begin_op/end_op 中”只解决提交一致性，不自动撤销中途失败的内存和缓存修改。
- 先解决目标扩容可能失败的路径，再做源名字删除；书面列出每一步失败后目录项、size、nlink、分配块和引用的恢复动作，不能把回滚本身依赖再次分配资源。
- 实施前提交全局锁序表：与 create/link/unlink 的父子锁顺序兼容，并覆盖交换源/目标目录的并发 rename。仅给 rename 自己增加锁不等于与其他目录写者互斥。
- 核算最坏情况下独立日志块数，含新目录块/间接块、位图、inode 与被覆盖文件回收，验证 `MAXOPBLOCKS=10` 的预算。无法证明时缩小首版范围并同步原计划，不能直接增大日志常量。

新增确定性崩溃用例，覆盖提交前、提交后未安装完、恢复后；保留同一个镜像重启。验证完整旧状态或完整新状态，不能只检查“某一个名字存在”。覆盖替换目标的大文件、仍打开的目标、同 inode 别名和满盘。缺少故障点时明确记为未验收，不用现有 crash 通过替代 rename 的证据。

##### 7.2 脚本与启动边界

- 区分 `sh file` 与直接 `exec(file, argv)`：前者由 Shell 打开脚本，后者才触发内核 shebang 分支。当前 Shell 主要从 stdin 读命令，必须增加文件参数入口和非交互模式；脚本模式不打印提示符，也不抢占交互终端。
- shebang 限制解释器绝对路径、可选参数数量、首行长度和最大解释层数；首版只允许一层，解释器仍是脚本则拒绝。脚本执行权限和解释器执行权限分别验证，参数加入后仍受 MAXARG 和用户栈大小限制。
- `/etc/rc` 以 root 执行前核对脚本及父目录所有者/权限；不存在可跳过，其他错误诊断后继续登录。为挂起脚本定义有界等待、进程组终止和回收策略，否则“失败不阻塞登录”不涵盖无限循环。
- 不在尚未支持的语法上编写 rc。允许的 stdin/stdout/stderr、终端前台组和启动子进程生命周期须显式规定，避免脚本读控制台吃掉登录输入。

##### 7.3 sleep 命名与复用

当前已有 `pause(ticks)`，定时器按约 0.1 秒调度；优先评估用户态 `sleep SECONDS` 复用该接口。严格检查数值、溢出和中断退出，不把 tick 参数命名为纳秒接口。若确实需要新 nanosleep，应先定义时间单位、舍入、剩余时间与信号中断契约，再决定 ABI。此建议需同步原计划 20.2，本文不宣称已变更其范围。

#### 8. 交付顺序与验收

| 单元 | 依赖 | 主要落点 | 完成条件 |
| --- | --- | --- | --- |
| A1 命令状态 | 无 | 用户命令、ulib、专用测试 | 成功/失败及短写结果可由 testrun 判定 |
| A2 Shell 状态 | A1；并入 20.3 | sh、test-shell.py | 状态传播、条件与作业控制共同通过 |
| B pwd | 无 | 新 pwd、UPROGS/help | 正常路径与明确限制均有测试 |
| C cp | O_EXCL 先交付 | sysfile、fcntl、cp | 不覆盖既有目标、并发与容量失败可验证 |
| D umask | 无；Shell 内建需协调 A2 | proc、sysproc/sysfile、sh | 继承、权限窗口和既有默认行为验证 |
| E 批次 20 完善 | 原批次对应子项 | rename/exec/init 等 | 锁序、日志预算、负向和崩溃用例齐备 |

新增系统调用需同步编号、分发表、声明和 `usys.pl`；新增程序同步 Makefile/help/用户指南。每批量化镜像剩余空间，保留既有 writebig 和 fslimit 需要的预算。使用小型专项程序或扩展现有测试入口，不修改 `user/usertests.c` 的既有断言。

代码批次按 [AGENTS.md](../AGENTS.md) 在 Linux/WSL2 串行运行以下完整链，分别设置 CPUS=1 和 CPUS=3；同一 checkout 不并发启动测试：

```sh
export CPUS=1  # 完成后改成 3，重复整条链
make fmt
python3 tests/test-harness.py
python3 tests/test-auth.py
make kernel/kernel fs.img
python3 tests/test-stage3.py
python3 tests/test-shell.py
python3 tests/test-xv6.py dedicated
python3 tests/test-xv6.py usertests
python3 tests/test-xv6.py crash
```

测试会重建 fs.img，先备份需要保留的账户和文件；本次文档工作未执行这些命令。干净提交上 `make fmt && git diff --exit-code` 应无差异。macOS 构建通过不替代 Linux 1/3 核回归，合并以 PR CI 为准。

实施时从上游最新 main 建独立 `codex/<主题>` 或对应批次分支，通过自己的 fork 提交 PR。记录问题、行为变化、测试结果、剩余限制；更新批次实施记录，不把本文提案直接标为完成。

#### 9. 本次文档检查记录

本次没有内核或用户程序行为变化。检查范围是本地源码证据、相对链接、UTF-8/LF 与空白；未运行构建、QEMU、单核/三核回归和格式化，原因是纯文档交付。当前终端缺少可直接调用的 clang-format，代码实施前需按 §2 解决。

原工作区已有 docs/README.md 修改和批次 14–20 未跟踪草稿；保留其内容，仅追加本文索引。不提交、不推送、不改写已有计划的实施状态。

<a id="entertainment-functions-design"></a>

### 娱乐功能开发设计：终端里的黑曜石游乐场

> 状态：已由批次 27 实施（T1–T4：fortune、postcard、maze、aquarium、life 与 selftest，可选镜像 `fs-toys.img`）；§11 的持久成就与实时街机仍延后。日期：2026-11-02。
> 依据：本地 HEAD `105d33e`、当前工作区[开发环境能力计划](#batch14-dev-experience-plan)与[基础功能完善设计](#basic-functions-design)。
> 目标：用少量用户态代码，让 OnyxOS 有几分钟可玩的内容，也让进程、管道和可重复测试变得直观。本设计不占用既有批次编号，不代表新增命令已可使用。

#### 1. 产品轮廓

统一入口拟为 `toy`，不为每个小游戏安装独立二进制。命令不带参数时打印玩法索引；各子命令可直接调用。第一版所有屏幕内容使用 ASCII，文档保留中文说明，避免把串口字体、中文宽度和 UTF-8 编辑能力作为运行前提。

| 玩法 | 示例（计划接口） | 小巧思 | 优先级 |
| --- | --- | --- | --- |
| 系统签语 | `/toy fortune --seed 42` | 一句与操作系统有关的小幽默，加一张种子编号签条 | P0，最小交付 |
| 管道明信片 | `/echo hello | /toy postcard` | 给命令输出盖上 OnyxOS 字符邮戳 | P0，与签语一起交付 |
| 进程水族箱 | `/toy aquarium --ansi --frames 20` | 进程是一条鱼，睡眠吐泡泡，停止时“冻住” | P1，系统特色展示 |
| 黑曜石迷宫 | `/toy maze --seed 42` | 同一编号同一地图，死路里藏着系统知识纸条 | P1，主要可玩内容 |
| 生命游戏 | `/toy life --pattern glider --steps 20` | 滑翔机像一封在终端中缓慢移动的信 | P2，纯逻辑小实验 |

推荐先做 fortune + postcard，建立公共输出与测试基础；然后做 maze，最后按兴趣加入 aquarium 和 life。每一阶段都能单独交付，不要求五项全部完成。

不自动修改登录横幅，不偷偷注册后台常驻程序，不把娱乐玩法插入原有 help/ps/top 的正常输出。用户显式运行才出现彩蛋。

#### 2. 现有能力与设计边界

| 源码证据 | 对设计的影响 |
| --- | --- |
| [console.c](../kernel/console.c) 通常在换行、EOF 或输入缓冲区满时提交输入 | 迷宫采用 `w/a/s/d` 后按回车；输入解析仍须处理一次 read 不等于完整一行 |
| ttyecho 仅 root 可用，服务于口令输入 | 游戏不调用它，不为了游戏放开权限；不承诺原始键盘模式 |
| [top.c](../user/top.c) 已使用 ANSI 清屏与光标归位 | 可提供显式 `--ansi` 动画；默认纯文本，不假设所有输出目标都是终端 |
| [sysinfo.h](../kernel/sysinfo.h)、[psinfo.h](../kernel/psinfo.h) 提供内存、I/O、进程状态 | 水族箱只读采样，不新增系统调用，不解析 ps 的文本输出 |
| [sysproc.c](../kernel/sysproc.c) 提供可中断的 pause | 动画使用 pause 让出 CPU，不忙等；目标帧率不等于实时保证 |
| [printf.c](../user/printf.c) 格式能力有限，逐字符输出且不返回写入状态 | 自己组装有界帧，再用可检查错误的输出函数写出，不依赖浮点或宽度格式符 |
| Shell 命令长度和参数个数较小，缺少完整引号语义 | 示例保持短小，文本通过 stdin 传入；不要求引号、变量或新 Shell 语法 |

第一版不做即时贪吃蛇、实时俄罗斯方块、音频、网络排行榜、图形窗口。它们需要新的输入或设备能力，不能靠不断轮询或借用口令接口凑出体验。

#### 3. 玩法一：系统签语 fortune

##### 3.1 交互与内容

`/toy fortune` 输出一条短签语；`--seed N` 选择可重现内容。内置约 24 条原创英文短句，每条不超过 72 个可见字符，集中存放在只读表中。例如：

```text
+-- OnyxOS / seed 42 --+
A sleeping process is also making progress: in its dreams.
```

以上只是排版和文案示例，不固定 seed 42 必须对应此句。

小巧思：少数签条是“反向鼓励”，如 `No panic today. A perfectly good adventure.`；也可附一条准确的命令提示。幽默内容不能冒充内核告警、真实性能结论或账户状态。

##### 3.2 规则与验收

- 默认用 uptime、PID、UID 混合成种子，只为变化，不称为真随机；不读取账户文件或口令。
- 固定内容版本、固定种子得到同一签语；没有 RTC，不称“今日运势”或承诺每天换签。
- 输出一次即退出，无存档，无后台行为。
- 验收覆盖每个词条索引、种子边界、非法数字、输出失败；固定种子结果作快照测试。

#### 4. 玩法二：管道明信片 postcard

##### 4.1 输入就是风景

```sh
/echo hello | /toy postcard
/toy fortune --seed 42 | /toy postcard
```

效果草图：

```text
+--------------------------------------+
| hello                                |
|                                      |
|                  [ONYX / RV64]        |
+--------------------------------------+
```

小巧思：邮戳使用固定 ASCII 图案，像一块切面的黑曜石；不使用宿主日期。输出仍是普通文本，可以再次进入管道或由用户显式重定向保存。

##### 4.2 输入与输出契约

- 最多保存 8 行，每行 38 个显示字符；长行按 38 列折行。最多读取 4096 字节，超过内容范围显示 `... truncated ...`，达到读取上限便关闭读取并退出，不为等待无限输入继续耗时。
- 制表符替换为空格，ESC 和其他控制字节替换成 `?`，非 ASCII 字节也替换；输入不能注入清屏、终端标题或伪造光标移动。
- 空输入生成空白卡片；截断是明示的展示行为，退出 0；read/write 错误退出 1；参数错误退出 2。
- 如果 stdin 是终端，需要 Ctrl-D 结束；文档优先展示有限管道输入。上游在达到读取上限后可能写失败，这是有界过滤器的已知行为。
- 不自动创建文件、不覆盖用户内容。保存使用已有 `>`，由用户承担其既有截断语义。

验收：空输入、无末尾换行、长行、多行、控制字符、恰好/超过上限、读写失败和提前关闭的管道；检查边框列宽以及没有输入来源的 ESC 泄漏。

#### 5. 玩法三：进程水族箱 aquarium

##### 5.1 系统状态成为动画

一个至多 60×18 的字符鱼缸，底部保留状态说明；默认每秒一帧，共 10 帧。`--frames N` 范围为 1–120；`--ansi` 才清屏重绘，普通模式逐帧输出带编号的快照。

| 真实数据 | 视觉映射 | 限制 |
| --- | --- | --- |
| 当前 UID 的进程 | 最多 8 条鱼，按 PID 排序挑选 | 其余显示 `+N more`，不因为进程多而无限增加绘制量 |
| RUNNING/RUNNABLE | `><>` 左右游动 | 只是状态表达，不代表精确 CPU 利用率 |
| SLEEPING | `><> o` 原地吐泡泡 | 不能把正常睡眠画成错误 |
| STOPPED | `><> [z]` 静止 | 不向进程发送任何信号 |
| ZOMBIE | 短暂显示 `x_x` | 快照可能看不到短命状态，不保证一定出现 |
| 系统空闲内存比例 | 底部水位刻度 | 是全系统指标，与当前 UID 的鱼数量口径不同 |
| 磁盘读写计数增量 | 有界气泡，最多每帧 3 个 | 是两次采样间增量，不是每条鱼的 I/O |

小巧思：底部有一块静止的“黑曜石”，上面写着 `idle is fine`。机器很安静时鱼缸也安静，不为了热闹创建假负载。

##### 5.2 实现边界

一次 psinfo 加一次 sysinfo 构成一帧的输入，不是原子快照。按 PID 关联前后状态；CPU 计数倒退或对象消失就丢弃旧动画状态。进程名字只打印可见 ASCII，截断到固定宽度，防止终端控制字符混入。

默认过滤当前 UID，虽然现有 psinfo 允许读取其他身份的统计，本玩法无需扩大展示范围。采样失败输出诊断并退出非 0，不能伪造一缸“正常鱼”。计数回退时重置增量基线，避免无符号下溢生成大量气泡。

不安装信号处理器、不隐藏光标、不切换备用屏幕、不设置持久颜色。Ctrl-C 沿用系统默认退出；Ctrl-Z/fg 沿用作业控制，恢复后重采样，不补播停顿期间的帧。正常退出输出换行；默认纯文本模式适合日志，ANSI 模式退出后可保留最后一帧。

验收分两层：合成快照验证每种鱼状态、数量限制和计数回退；真实 QEMU 验证有限运行、Ctrl-C、Ctrl-Z/fg、同 UID 过滤和采样错误。不能用真实调度结果断言某条鱼每次必须游到同一坐标。

#### 6. 玩法四：黑曜石迷宫 maze

##### 6.1 轻量的回合制探险

```sh
/toy maze --seed 42
```

地图固定为 21×11，`#` 是墙，`@` 是玩家，`O` 是出口，`*` 是碎片，`?` 是纸条。每次输入一条命令并回车：`w/a/s/d` 移动、`h` 看提示、`q` 退出。默认输出完整新地图；可选 `--ansi` 重绘。

小巧思：地图叫“页表洞穴”，死路里藏着三张短纸条，例如 `A page fault can be a beginning, not an ending.`。收集碎片只是可选奖励，不影响通关；不把它们与真实页表、文件或资源绑定。

##### 6.2 可重现生成与计分

- 使用迭代回溯生成连通迷宫，显式固定长度栈，不用递归消耗单页用户栈；起点和出口位于同一连通分量。
- 出口选为距起点较远的可达格子，平局按固定坐标顺序决定；碎片和纸条放在不同的可达格，不覆盖起点/出口。
- 地图由 `规则版本 + seed` 决定，展示挑战编号，如 `M1-42`。输入动作顺序相同就得到相同终局，可在两台开发机间分享。
- 不做时间排名：QEMU 宿主速度不同。记录有效移动次数、撞墙次数、收集数量以及是否使用提示，彼此独立显示，不写复杂且可被绕过的综合分数。
- `h` 显示下一步路径并将本局标记为 `assisted`；重复查看不让角色移动。提示路径计算也使用有界队列。
- 通关后输出结果卡，不自动存档；`q`、EOF 为正常结束，返回 0；输入错误提示后继续，内部错误返回 1。

##### 6.3 输入与恢复

使用有界行读取器，超长行一直丢弃到换行/EOF 后只报一次错误，不把余下字节当作新的移动。每行仅接受一个动作字符及可选空白；不因任意多个字符一次推进多回合。

状态只在内存中。Ctrl-Z 后可以 fg 继续；Ctrl-C 或进程退出会丢失本局，这是首版明确行为。没有可靠的原子存档机制前，不在用户目录里悄悄创建分数文件。

验收：若干固定种子地图快照、所有可行走格连通、出口与道具合法、提示确实通往出口、碰墙不移动、动作回放一致、长输入/EOF/中断。测试程序可自动解出地图，验证真实终局，而不只检查屏幕出现 `win`。

#### 7. 玩法五：生命游戏 life

`/toy life --pattern glider --steps 20`；另支持 `blinker` 和 `block`。固定 40×12 网格，采用普通生命游戏的 B3/S23 规则，边界外始终为空，不做环面回绕。使用双缓冲，避免原地更新影响同一代的邻居计算。

默认纯文本展示逐代快照；`--ansi` 每 5 ticks 重绘一次，最多 100 步。小巧思是在画面下方显示 `generation / alive`，让玩家看到“闪烁”并不等于程序卡住。

无用户输入，无随机初始盘面，无保存。验收用 block 不变、blinker 两代恢复、glider 在远离边界时四代平移，以及边缘消亡和空盘面；断言内部网格，不靠观察动画判断正确。

#### 8. 共用实现与资源预算

拟新增 `user/toy.c` 作为分发入口，`user/toy_util.c/.h` 提供输入、整数解析、伪随机、帧缓冲和输出辅助；较大的玩法按需拆成 `user/toy_maze.c` 等模块，通过 Makefile 为 `user/_toy` 显式链接。第一步不创建通用游戏框架，不引入第三方库。

##### 8.1 确定性与输出

- PRNG 固定为使用 32 位无符号运算的 xorshift32，种子 0 映射到固定非零值；实现与测试固定算法版本。只用于娱乐，不提供密码学随机性。
- 严格解析十进制无符号种子，拒绝溢出、负号和尾随垃圾；步数和帧数也检查范围，不使用 atoi 静默接受非法输入。
- 写入循环处理短写；write 返回 0 或负数就报错退出，禁止死循环。可复用基础功能文档提出的 writeall；若该功能尚未落地，先提供 toy 内部版本，避免形成未声明依赖。
- 帧缓冲、地图、队列放在有界静态存储区，不把大数组放进栈。格式化前核算容量，留末尾换行空间。
- `--ansi` 只发送清屏/归位序列；默认不发送 ESC，无需 isatty 或终端尺寸查询。

##### 8.2 预算（设计目标，尚无测量）

| 资源 | 目标 |
| --- | --- |
| 进程 | 一次 toy 只运行一个进程，不为鱼/格子创建进程 |
| fd | 复用 stdin/stdout/stderr，不自动打开文件 |
| 自有静态缓冲与堆 | 总计不超过 32 KiB，不含程序代码和系统调用临时开销 |
| 单帧输出 | 不超过 2 KiB，优先整帧写入 |
| 动画刷新 | aquarium 1 Hz，life 2 Hz；用 pause 睡眠 |
| 打包后磁盘占用增量 | 目标不超过 96 KiB，含实际镜像内二进制；超出先减少内容或拆交付 |
| 固定逻辑自检 | 单次目标低于 5 秒；以实测记录为准 |

不能用 `size` 的代码段大小代替实际镜像占用。按 mkfs 输出和 fsinfo 比较装入前后剩余块数，同时维持既有 writebig/fslimit 容量要求。

#### 9. 构建、环境与安装方式

##### 9.1 开发环境

遵循 [AGENTS.md](../AGENTS.md)，复用已有环境，不为小游戏新建环境或安装运行时依赖。

| 组件 | 要求 |
| --- | --- |
| 目标 | RISC-V rv64gc，QEMU virt，默认 128 MiB；验证 CPUS=1/3 |
| Linux | GCC/binutils 交叉工具链，全部工具在同一 Linux 环境 |
| macOS | Xcode Command Line Tools + RISC-V 工具链；当前 CI 仅构建 |
| Windows | WSL2 内执行 Git、Python、构建、QEMU；仓库推荐在 Linux 文件系统 |
| Python | ≥3.11，推荐 3.12，仅标准库 |
| QEMU | qemu-system-riscv64 ≥7.2 |
| 格式与构建 | clang-format 21.x、GNU make、宿主 gcc/cc、Perl、bc、Git |

本次沿用同日基础功能扫描的环境记录：Darwin arm64、Python 3.14.6、RISC-V GCC 16.2.0、QEMU 11.1.2、GNU make 3.81、Apple clang 21.0.0；当时 PATH 中找不到 clang-format。本次未重新探测或安装工具，也未运行构建。代码实施前重新核对实际终端环境，不能将此记录当作已通过构建的证明。

##### 9.2 可选镜像

建议先提供独立娱乐镜像，避免新增内容挤占默认测试镜像：

- 拟新增 `make fs-toys.img`：用现有 mkfs，以常规 UPROGS 加 `user/_toy` 生成独立镜像。
- 拟新增 `make qemu-toys CPUS=1`：复用现有内核、QEMU 版本检查和设备参数，只替换磁盘路径；不能不慎同时挂载 fs.img 与 fs-toys.img。
- 默认 `make qemu` 与 fs.img 不包含 toy，默认回归集合保持原样。help 可在扩展镜像提供说明，默认镜像不能把 toy 列为已安装命令。
- 新镜像与用户二进制加入构建产物忽略规则和 clean 清理范围；明确 clean 会删除娱乐镜像。不要重用测试日志作为存档。
- 镜像若因依赖更新而重建，会重置其内容；它不是持久存档服务。

以上 Makefile 目标目前不存在，实施时才新增。小游戏不依赖批次 14–20 的 DevLink、rename 或 sleep；动画复用现有 pause。

#### 10. 测试与交付步骤

##### 10.1 建议拆分

| 步骤 | 范围 | 退出条件 |
| --- | --- | --- |
| T1 | toy 入口、公共工具、fortune/postcard、可选镜像 | 固定输出、边界、输出失败与管道测试通过 |
| T2 | maze | 连通性、自动解题、回放与交互退出通过 |
| T3 | aquarium | 合成状态映射、真实采样和作业控制通过 |
| T4 | life | 三种图案、边界和有限动画通过 |

只合并已完成子命令；未实现的条目不出现在运行时菜单。每步同步 Makefile、命令帮助、USER_GUIDE 与批次实施记录，文档保留“已实施/未实施”的区别。

##### 10.2 测试入口设计

拟增加 `/toy selftest`，直接调用同一份纯逻辑函数，验证 PRNG、迷宫、生命游戏和快照渲染；不得用重复实现的逻辑互相证明。宿主 Python 只负责启动 QEMU、提供输入、检查退出码及少量关键输出。

拟增加 `test-toys.py --cpus 1` / `--cpus 3`，明确选择 fs-toys.img，不复用会悄悄重建 fs.img 的现有用例路径。真实终端测试覆盖：

1. root、alice 都可运行，不需要提权；不读写其他用户文件。
2. 固定种子与输入得到固定结果；同一规则版本在 1/3 核结果一致。
3. 默认输出无 ESC；显式 ANSI 模式帧数有界，退出后 Shell 可继续使用。
4. Ctrl-C、Ctrl-Z/fg、EOF、非法参数和超长输入不导致 Shell 退出或资源持续增长。
5. 动画暂停有界、无忙等；不使用精确墙钟帧率作为 CI 断言。
6. 输出管道提前关闭、帧缓冲不足、读取错误均非 0 退出；通过可控输入/测试钩子触发，不能只审查代码。

原有 fs.img 仍按 AGENTS.md 完整验证链运行：make fmt、test-harness.py、test-auth.py、构建、test-stage3.py、test-shell.py、test-xv6.py 的 dedicated/usertests/crash，分别 CPUS=1/3。扩展镜像另跑娱乐测试及容量相关回归，记录新增镜像占用和耗时。修改 QEMU 测试驱动时，补其错误路径测试。同一 checkout 内串行执行，测试前备份需要保留的镜像。

macOS 至少构建默认与娱乐镜像；Linux/WSL2 跑单核/三核，最终以 PR CI 为准。不放宽既有断言或为动画增加全局超时。

#### 11. 后续彩蛋与明确延后项

- **种子交换卡**：迷宫通关输出 `M1-seed` 和动作数，朋友输入同编号即可挑战；无需联网、账户和数据库。
- **隐藏的安静结局**：迷宫不收集任何碎片也能通关，结语为 `You carried nothing. You still made it.`，不惩罚不同玩法。
- **系统小展览**：水族箱后续可增加“内存花园”皮肤，但仍共用采样与渲染逻辑，不添加新守护进程。
- **持久成就**：暂缓。等排他创建、原子发布和用户私有状态目录有明确契约后再设计；不采用共享 root 可写分数文件。
- **实时街机**：暂缓。先单独设计前台终端的原始输入模式、恢复规则与权限边界，不能夹在小游戏实现中修改 console 全局行为。

本次交付仅为开发文档：无运行时行为变化，没有执行构建或 QEMU 验证；检查文档链接、UTF-8/LF 与空白。所有效果图均为文本草图，资源预算和时间目标均待实施后实测。

## 早期批次设计

<a id="batch5-plan"></a>

### 批次 5 实施计划 / Batch 5 Implementation Plan

> 历史设计记录：正文中的“当前”、工具链、镜像容量、结构大小及源码行号对应批次 4–8 的开发时点，不代表最新版本。现状以 [miniOS 路线图](#minios-roadmap)、[阶段三验证](#stage3-validation)和[阶段四验证](#stage4-validation)为准；历史分支归属见[完整性审计](#integrity-audit)。

> 本文档针对 `README.md` 所声明的批次 1–4 能力做一次逐项核对，并把核对中发现的三处落差整理为批次 5 的可执行范围。
>
> 状态：**批次 5 全部完成，已在 WSL 验证通过。** 本机无 RISC-V 工具链，所有改动均由用户在 WSL 中 `make` 编译并跑通 `usertests`。
>
> **批次 6（调度器优先级 + `setprio`）已在分支 `batch6-priority-scheduling` 上落地**，设计要点、三个工程取舍与自检方法写在 `README.md` 的批次 6 小节。本文档 §7.1–7.2 的选型分析（为什么选优先级而不是 COW/`/proc`）与关键发现（`_pad` 是免费的 4 字节）已据此实现，保留作为决策记录。
>
> **批次 7（`kalloc` 页状态表 / 双重释放检测）已在分支 `batch7-kalloc-debug` 上完成并在 WSL 验证通过**（`kmemtest` 守恒、`neofetch` 页数、`usertests` 全过），要点与取舍见 `README.md` 的批次 7 小节。§7.3 把它排在批次 6 之后、COW 之前，因为它同时是 COW 引用计数的落点。

> **批次 8（写时复制 fork）已在分支 `batch8-cow-fork` 上完成并在 WSL 验证通过**（`cowtest` 四项断言全过、`neofetch` 读数自洽、`usertests` 全过）：批次 7 的每页状态表升级为引用计数，`uvmcopy()` 改为共享父页并标只读，`cowfault()` 处理写缺页（含"独占页免拷贝"快捷路径），`copyout()` 也走 COW（内核同样是写者）。要点、三条工程取舍与 `cowtest` 的四项断言写在 `README.md` 的批次 8 小节；`struct sysinfo` 追加 `pages_shared` / `pages_shared_ref` / `kref_calls` / `cow_faults` / `cow_copies` 五个字段。
>
> | 项 | 内容 | 状态 |
> | --- | --- | --- |
> | 5.1 | `fsstat` 补 `nmeta`，`df` 输出整盘/数据块双口径 | ✅ 已在 WSL 验证通过 |
> | 5.2 | `SYS_sysinfo = 28`，暴露运行时在线 hart 数 | ✅ 已在 WSL 验证通过 |
> | 5.3 | 磁盘 I/O 与 bcache 命中率计数 | ✅ 已在 WSL 验证通过 |
> | 5.4 | `vmfault` 缺页计数 | ✅ 已在 WSL 验证通过 |
>
> 实施说明：5.2–5.4 共享同一个 `struct sysinfo` 共享头，拆开做会出现"字段恒为 0"的中间态，因此一次交付。

---

#### 1. 核对结论：文档声明 vs 代码实证

核对方式为直接读取工作区源码，逐项定位到文件与行号。**未发现文档虚报**。

| 文档声明 | 代码实证 | 结论 |
| --- | --- | --- |
| 新增 syscall 编号 23–27 | `kernel/syscall.h` 尾部 5 条定义；`kernel/syscall.c` 分发表 5 项 | ✅ |
| 新增 9 个用户程序 | `Makefile:153-161` 的 `UPROGS` 尾部 9 项，共 29 项 | ✅ |
| `sizeof(struct psinfo) == 64` | `kernel/psinfo.h`：`_pad` + 4 个 uint64 + `name[16]`，无尾部填充 | ✅ |
| 编译期页面断言 | `kernel/proc.c:14-15` `psinfo_fits_one_page[]` | ✅ |
| RSS 走页表树 | `kernel/vm.c:497 rsswalk()` / `:549 vm_rss()`，`psinfo()` 持 `p->lock` 调用 | ✅ |
| `waitx` 在 `kexit()` 冻结账目 | `kernel/proc.c:391-392` 写 `xutime`/`xktime`；`kwait()` 已是三参数版本 | ✅ |
| 空闲内存 O(1) + O(N) 对照 | `defs.h:67-68` 同时导出 `freemem_walk()` 与 `freemem()` | ✅ |
| 块/inode 用量 O(1) + O(N) 对照 | `defs.h:59-61` 导出 `fscount_scan()` / `fscount_walk()` / `fsinfo()` | ✅ |
| `df` 元数据为 47 块 | 见 §3.1 推导，`nmeta = 2 + 31 + 13 + 1 = 47` | ✅ |

---

#### 2. 当前能力盘点

四个批次交付的是**同一套模式的复用**：内核加一个 O(1) 计数器或一次性快照 → 一个只读 syscall 导出 → 一个用户程序格式化打印。项目仍处于"只读观测"阶段，没有任何机制类改造。

| 层 | 内容 |
| --- | --- |
| 内核数据源 | `kmem.nfree`（kalloc/kfree）、`p->u_ticks`/`k_ticks`（`clockintr()` 按 hart 计费，`sstatus.SPP` 拆分）、16 KiB 无锁日志环（`kputc()` tee）、`vm_rss()`、`fs_nused_blocks`/`fs_nused_inodes` |
| 系统调用 | 23 `psinfo` / 24 `freemem` / 25 `klog` / 26 `waitx` / 27 `fsinfo` |
| 用户程序 | `ps` `free` `dmesg` `top` `neofetch` `cputest` `df` `waitxtest` `help` |
| 共享头 | `kernel/psinfo.h` / `kernel/minios.h` / `kernel/fsstat.h` |

**贯穿性工程习惯**（后续批次应延续）：每个 O(1) 计数器配一个 O(N) 参考实现作对照（`freemem_walk()`、`fscount_walk()`），导出到 `defs.h` 但不被生产路径调用；并发取舍一律写进注释并说明为何用 relaxed atomic 而非自旋锁。

---

#### 3. 已确认的三处落差

##### G1 — `df` 的数据块口径无法计算

`README.md` 的「已知限制」写道："想看数据块余量，应从 total 中扣掉 `nmeta`"。但 `kernel/fsstat.h` 只有 `blocksize` / `blocks` / `blocksfree` / `inodes` / `inodesfree` 五个字段，用户态拿不到 `nmeta`，**这条建议当前无法执行**。

##### G2 — 运行时在线 hart 数缺失

`user/neofetch.c:36` 打印的是编译期常量 `NCPU`（8），而实际启动参数是 `-smp 3`。内核中确实没有在线 hart 计数器：`grep ncpu` 仅命中 `struct cpu cpus[NCPU]` 的定义与声明。

##### G3 — `struct psinfo` 字段余量为零

`64 × NPROC(64) = 4096 = PGSIZE`，断言已踩满。**任何"给 `ps` 加一列"的需求都必须先让快照跨两页**，否则编译失败。这是有意的护栏，但它是批次 5 及以后所有"扩展 `ps`"类需求的前置约束。

---

#### 4. 批次 5 范围

四项，全部属于"沿用既有骨架、每项可独立验证"的模式，**不引入任何新的内核机制**。建议按 5.1 → 5.4 的顺序实现，每项一个 commit。

##### 5.1 `fsstat` 补 `nmeta`，`df` 输出双口径

**改动清单**

| 文件 | 改动 |
| --- | --- |
| `kernel/fsstat.h` | 增加 `uint64 nmeta;`（共享头无页大小约束，可直接加字段） |
| `kernel/fs.c` | `fsinfo()` 填 `st->nmeta` |
| `user/df.c` | 增加一行"数据块口径"输出 |

**实现要点：`nmeta` 不必重算，一个减法即可**

`mkfs/mkfs.c:96-97` 定义 `nmeta = 2 + nlog + ninodeblocks + nbitmap`，`nblocks = FSSIZE - nmeta`，因此

```
nmeta = sb.size - sb.nblocks
```

这比在核心里重算 inode 块数与位图块数更可靠——它复用 mkfs 自己算出的结果，避免两侧常量漂移。代入默认配置验算：

```
nlog         = LOGBLOCKS + 1 = 30 + 1 = 31
ninodeblocks = NINODES / IPB + 1 = 200 / 16 + 1 = 13
nbitmap      = FSSIZE / BPB + 1 = 2000 / 8192 + 1 = 1
nmeta        = 2 + 31 + 13 + 1 = 47   ✓ 与 README 记录的 47 块一致
nblocks      = 2000 - 47 = 1953
```

**验证标准**

- `df` 新增行的总量应为 **1953** 块，而非 2000（**注，2026-10-02**：批次 11 把 `FSSIZE` 提到 2400，现在的总量是 2353 块；1953 是当时的读数）；
- 出厂镜像首次启动后 `used` 应为 **1281 块**（1328 − 47，与 README 记录的"1281 块存放 README 与 29 个程序"精确吻合）;
- 不变式：`nmeta + nblocks == blocks`，可在 `df` 内断言。

**取舍**：`nmeta` 是只读的布局常量，不是计数器，因此它不需要 relaxed atomic，也不破坏"O(1) 计数器"的一致性模型。另需注意共享头加字段后内核与用户态必须同时重编译——这在 `make` 流程中是自动的，但若只单独重编 `user/` 会出现布局不一致。

##### 5.2 新增 `SYS_sysinfo = 28`：运行时系统信息

**为什么另起一个 syscall**：`psinfo` 无字段余量（G3），`fsstat` 的语义是"文件系统用量"，塞入 hart 数会破坏其单一职责。因此新建 `kernel/sysinfo.h` 共享头，与 `psinfo.h` / `fsstat.h` 形成第四个同类文件。

**建议的布局**（一次定型，避免后续反复加字段）

```c
struct sysinfo {
  uint64 ncpu_online;   // harts that have reached scheduler()
  uint64 ncpu_max;      // NCPU, the compile-time cap
  uint64 mem_total;     // MINIOS_MEM_TOTAL
  uint64 mem_free;      // freemem() at the same instant (consistent snapshot)
  uint64 disk_reads;    // physical block reads
  uint64 disk_writes;   // physical block writes
  uint64 bcache_hits;   // bget found the block already cached
  uint64 bcache_misses; // bget had to take a fresh slot
  uint64 vmfaults;      // vmfault() calls (demand paging)
};
```

**在线 hart 计数器：加在 `main()` 进入 `scheduler()` 之前**

```c
  // Every hart arrives here after its own initialisation is complete, so
  // the counter measures "harts that are actually scheduling", not the
  // compile-time cap NCPU.  hart 0 arrives last because it does all the
  // boot-time device setup first.
  __atomic_fetch_add(&ncpu_online, 1, __ATOMIC_RELAXED);
  scheduler();
```

**语义细节（必须写进注释）**：该计数是"已进入调度器的 hart 数"，不是 QEMU 配置的 `-smp` 值。若某 hart 尚未完成初始化，读到的是偏小的值；这是有意的——观测"真实在线"比观测"配置上限"更有价值。计数单调递增、单次写入，用 relaxed atomic 与 `started` 标志的 release/acquire 发布语义区分开：后者是同步，前者是统计。

**为什么 `mem_free` 放进 `sysinfo`**：单次 syscall 返回同一时刻的一致快照。分别调用 `freemem()` 与 `sysinfo()` 之间内存数量会变化，前者作为独立 syscall 仍保留（语义单一、O(1)）。

**验证标准**

- `neofetch` 的 cpus 行改为读 `sysinfo().ncpu_online`，默认 `-smp 3` 下应显示 **3**；
- 用 `make qemu CPUS=1` 与 `CPUS=4` 各跑一次，读数应为 1 与 4；
- 同时撤掉 `README.md` 中"`neofetch` 报告的是编译期上限"这条限制。

##### 5.3 磁盘 I/O 与 bcache 命中率

**两个互补的计数层**，刻意分开以便区分"逻辑访问"与"物理 I/O"：

| 层 | 计数点 | 含义 |
| --- | --- | --- |
| 缓存层 | `kernel/bio.c` 的 `bget()` 两个返回分支 | `bcache_hits` / `bcache_misses`，即逻辑块访问是否命中 |
| 物理层 | `kernel/virtio_disk.c` 的 `virtio_disk_rw()`，按 `write` 参数分流 | `disk_reads` / `disk_writes`，即真实设备 I/O 次数 |

**取舍**：`bget()` 的两处递增位于 `bcache.lock` 临界区之内，`virtio_disk_rw()` 则不在任何锁内——两处一律用 relaxed atomic，**绝不为计数加新锁**。理由与批次 4 的 `fs_nused_blocks` 相同：计数点已在既有临界区中，再加锁只引入锁序反转风险而无精度收益。

**命中率的口径必须写清楚**：`bcache_misses` 计的是"未命中缓存、需要从 LRU 取一个槽位"，**不等于**磁盘读次数。新取的槽 `valid = 0`，只有后续 `bread()` 才会真正读盘；`bwrite()` 路径不会。因此跨层只能给出不等式 `disk_reads ≥ (由 bread 触发的 miss)`，不构成可断言的等式。

**验证方法（与批次 1/4 不同，这里没有可扫描的 O(N) 真值）**

1. **同层恒真不变式**：`bcache_hits + bcache_misses == bget()` 总调用次数；
2. **量级对照**：连续执行两次 `ls`，第二次的 `bcache_hits` 增量应远大于 `disk_reads` 增量；
3. **负载对照**：`stressfs` 前后取差值，`disk_writes` 应显著增长（日志提交走 `bwrite`）；
4. **外部真值（进阶，可选）**：在 QEMU 的 `-nographic` 下按 `Ctrl-a c` 进入 monitor 执行 `info blockstats`，其 `rd_bytes` / `wr_bytes` 除以 1024 应与 `disk_reads` / `disk_writes` 同量级。**注意这只是近似对照**：QEMU 可能做预取与对齐，量级一致即可，不要求逐块相等。

这是本批次唯一一项**无法沿用"O(1) 计数器 vs O(N) 遍历"校验套路**的能力，需要在 README 中明确说明其校验方式不同，避免后来者误以为漏了参考实现。

##### 5.4 `vmfault` 缺页计数

一次 `__atomic_fetch_add` 加在 `kernel/vm.c:459 vmfault()` 入口，随 `sysinfo` 一起导出。

**价值**：这是唯一能直接观测惰性 `sbrk` 实际效果的指标——`rss` 告诉用户"现在占了多少"，`vmfaults` 告诉用户"分配是逐步发生的"。两者配对才能解释为什么 `vsz` 可以远大于 `rss`。

**口径说明**：`vmfault()` 也会被 `copyin`/`copyout` 路径间接触发，因此它统计的是"按需分配页的次数"，不严格等于"用户态缺页陷入次数"。注释中需写明，避免与 `trap.c` 中 `r_scause()==13/15` 的分支混淆。

**实现时的一处调整**：计数点从函数入口移到了 `mappages()` 成功之后。入口计数会把 `va >= psz` 与 `ismapped()` 这两种无效调用一并计入，而移到成功路径后，该数字直接等于"新映射的页数"，可以与 `rss` 的增长直接对照。

**验证**：用 `usertests` 的惰性 sbrk 用例，观察 `vmfaults` 在访问新页区间时增长，且增量与访问的页数同量级。

---

#### 5. 交付物清单

| 类别 | 文件 |
| --- | --- |
| 新增 | `kernel/sysinfo.h`、`user/sysinfo.c`（或并入 `neofetch`，见下） |
| 修改 | `kernel/fsstat.h`、`kernel/fs.c`、`kernel/bio.c`、`kernel/virtio_disk.c`、`kernel/vm.c`、`kernel/main.c`、`kernel/proc.c`（`ncpu_online` 定义）、`kernel/syscall.h`、`kernel/syscall.c`、`kernel/sysproc.c`、`kernel/defs.h`、`user/df.c`、`user/neofetch.c`、`user/user.h`、`user/usys.pl`、`Makefile`、`README.md` |

**未决**：是否新增 `iostat` 用户程序，或让 `neofetch` 与 `top` 直接展示 `sysinfo` 字段。倾向**不新增程序**——批次 5 的四项都不构成"值得独立成命令"的复杂度，塞进 `neofetch` 即可保持镜像精简（当前 29 个程序，`help` 索引已承载 28 条）。若后续 `sysinfo` 字段继续增长，再考虑独立 `iostat`。

---

#### 6. 风险与硬约束

1. **`struct psinfo` 零余量（G3）**：批次 5 的四项都刻意绕开了它。若将来必须给 `ps` 加列，需先把快照改为跨两页（两次 `copyout` 或一次性 `kalloc` 两页），这是一次独立的、值得单独成 commit 的改造。
2. **共享头加字段的耦合**：`fsstat.h` 与 `sysinfo.h` 被内核和用户态同时包含，任一侧单独重编都会导致布局不一致。`make` 会正确处理，但**不要手工只编 `user/`**。
3. **`fsstat` 加字段后 `df` 的输出宽度**：现有打印用固定空格对齐，新行需重新对齐，否则破坏可读性。
4. **`neofetch` 移除 `NCPU` 后 `kernel/param.h` 的包含关系**：`neofetch.c` 为使用 `NPROC` 引入了 `param.h`，改造后需确认仍被 `psinfo.h` 间接满足或显式保留。
5. **本机无工具链**：全部改动只能做静态审查。特别需要自查 `defs.h` 的 tag 前向声明块是否登记了新 struct（`struct sysinfo;`），否则 `void f(struct sysinfo*)` 会触发 `declared inside parameter list [-Werror]`。
6. **`-Wall -Werror` 零诊断**是项目基线，任何未使用变量（例如新计数器若只写不读）都会中断编译。

---

#### 7. 批次 6 及以后展望

##### 7.1 开发者视角：批次 6 选优先级调度，而不是继续加观测

**三条理由**

1. **观测已接近饱和**。4 个批次、5 个 syscall、9 个程序全部是只读的；再加 I/O 计数、缺页计数、锁争用计数，本质是同一套"计数器 + syscall + 打印程序"模式的第 N 次复用，边际学习价值已经很低。观测设施应该开始被当作**验证工具**使用。
2. **它是唯一能让已有设施从"展品"变成"仪器"的候选**。`top` 的 `dcpu` / `busy%` 恰好是验证调度策略的天然度量：高优先级进程应获得显著更大的 `busy%`。相比之下 COW 需要人为构造内存压力才能证明自己生效（本机没有），`/proc` 需要靠 `cat` 之外的间接手段观察。**"新机制必须能被已有观测设施直接验证"是本项目最有价值的筛选标准。**
3. **改动局部且不撞 G3**。只涉及 `proc.c` 的 `scheduler()`、`struct proc` 一个字段、一个 syscall，不触碰内存语义，也不会与 `struct psinfo` 的零余量冲突（见下）。

**关键技术发现：`_pad` 是免费的 4 字节**

`kernel/psinfo.h:28` 的 `int _pad` 是显式填充位，全仓库只在 `kernel/proc.c:757` 被赋值一次（`e->_pad = 0;`）。把它改名为 `int prio` 并填入真实值，**`sizeof(struct psinfo)` 仍然是 64 字节**，编译期断言不受影响。因此"给 `ps` 加一列优先级"**不需要**先做快照跨两页改造——该选项的最大成本被消除了。§6 第 1 条的风险可以推迟到真正需要第 10 个字段时再处理。

##### 7.2 实施要点

| 改动 | 要点 |
| --- | --- |
| `kernel/proc.h` | `struct proc` 增加 `int prio`。**必须放在 `p->lock` 保护的那一段**，而不是 "private to the process" 段——`setprio()` 写它、`scheduler()` 读它，存在真实的跨 hart 并发 |
| `kernel/proc.c` | `allocproc()` 给默认优先级；`scheduler()` 由"取第一个 RUNNABLE"改为"取 prio 最小者"；`psinfo()` 填 `prio` |
| `kernel/psinfo.h` | `_pad` 改名为 `prio`（sizeof 不变） |
| `kernel/syscall.h/.c`、`kernel/sysproc.c` | 新增 `SYS_setprio = 29`：`int setprio(int pid, int prio);`。**这是本项目第一个写型 syscall**，此前 23–27 全部只读 |
| `user/ps.c` | 增加 `prio` 列 |
| 新增 `user/priotest.c` | 自检程序，见下方验证 |

**三个必须显式写进注释的取舍**

1. **静态优先级一定会饥饿**。`kernel/trap.c:85-86` 与 `157-158` 表明每个 tick 都会调用 `yield()`，调度器每次都会重新择优；因此低优先级进程只在高优先级进程全部阻塞时才能运行。**必须配老化（aging）**，否则 `usertests` 里大量并发子进程的场景会间歇性失败——这不是理论风险。建议直接把优先级衰减做成 MLFQ 的形状。
2. **无权限模型**。xv6 没有 uid/gid，`setprio()` 无法做任何权限检查，任何进程可以修改任何进程的优先级。显式声明为教学简化。
3. **两遍扫描的 pid 复用竞态**。第一遍扫描选出候选后必须释放 `p->lock`（不能持锁跨越 `swtch`），第二遍重新持锁确认 `state == RUNNABLE`。若该 pid 在两次扫描之间被回收并复用，第二遍可能匹配到另一个进程——宽容处理即可（它同样是 runnable 的），但必须在注释中写明这是**设计选择**而非疏漏。

**验证**

- 新增 `priotest`：两个 CPU 密集子进程，一个设高优先级、一个设低优先级，跑固定 tick 数后用 `psinfo()` 读回两者 `u_ticks`，断言差距方向正确且比例合理；
- **老化验证**：让高优先级进程持续运行，低优先级进程的 tick 计数仍须推进（不为 0），否则老化没生效；
- 交互验证：后台跑一个低优先级 `cputest`，用 `top` 观察 `busy%` 是否被高优先级进程压制；
- **回归**：完整 `usertests` 必须全过（这是饥饿风险的守门人）。

##### 7.3 其余候选与排序

| 档 | 内容 | 说明 |
| --- | --- | --- |
| 档 2（批次 7） | `kalloc` 页状态数组：双重释放检测、按调用点归类的泄漏视图 | 需要约 32 KB 的状态表（128 MiB / 4 KiB）。**与 COW fork 有耦合**：COW 引入共享页后引用计数与 RSS 语义都要重定义，合并做比分开做返工少。另有候选：自旋锁争用计数（`acquire()` 自旋次数），可与批次 5 的 I/O 计数同风格 |
| 档 3（批次 8+） | COW fork、信号投递、`/proc` 伪文件系统 | 逐项单独成批次 |

**明确不做（附理由）**

- **COW fork**：RSS 语义需重定义，且与 `struct psinfo` 零余量交互；更关键的是 miniOS 没有内存压力，收益无法被观测。等批次 7 的 kalloc 引用计数设施就绪后再做。
- **信号投递**：唯一收益是让 `top` 常驻，而有界刷新已经够用，收益单薄。
- **`/proc` 伪文件系统**：架构价值最高（把 5 个观测 syscall 统一到文件接口，学习主题是 VFS 与设备层），但改动面大、验证手段间接，建议排在机制类改造之后。

**建议顺序**：批次 5 收尾（§4）→ 批次 6 优先级调度 → 批次 7 `kalloc` 调试设施 → 批次 8 COW 或 `/proc`。

#### 附：批次 5 完成后应新增的不变式

| 不变式 | 校验位置 |
| --- | --- |
| `nmeta + nblocks == blocks` | `df`，且 `nmeta == 47` |
| `bcache_hits + bcache_misses == bget()` 调用次数 | `sysinfo`，同层恒真 |
| `disk_reads + disk_writes == virtio_disk_rw()` 调用次数 | `sysinfo`，同层恒真 |
| `ncpu_online <= NCPU`，且等于 `-smp` 配置值 | `neofetch`，配合 `CPUS=` 变参验证 |

<a id="batch11-plan"></a>

### 批次 11 计划：用户身份与权限（阶段三）

> 状态（2026-10-03）：五批均已实现；最终接口与验收见 [阶段三验证记录](#stage3-validation)。下文保留原始设计过程，现状以该记录与代码为准。
> 若需改选，见每条的"影响面"。
> 基线：上游 `56b9bf7`（阶段一、二已完成并合并）。分支：`batch11-identity-permissions`。
> 依据：`docs/minios-roadmap.md` §5 列出的六项要求；本文是它的落地设计与风险清单。

最终实现与原计划的差异：默认启动始终认证，CI 显式输入教学 root 口令；账户使用单块内固定长度二进制数据库，三账户固定预置、root 可改密；使用 PBKDF2-HMAC-SHA256 和构建主机随机盐；`psinfo` 为 72 字节记录、两独立页快照；新增 root-only `ttyecho` 隐藏口令输入。未提供账户增删、自助改密和完整登录会话隔离。

---

#### 1. 这一批和前面九批的性质不同

前面九批都是「加能力」：新系统调用、新计数器、新调度策略、新内存语义。**这一批是第一次改磁盘格式** —— inode 要记住属主与权限位，而 `fs.img` 是持久状态，改错了不是重新编译能修的。

它同时改的是**安全语义**。权限检查漏一处，症状不是崩溃，而是**静默的越权**：程序照常运行，只是不该读的读到了。因此每一批的验收都必须包含**负向用例**（该拒绝的必须被拒绝），只测「正向能用」等于没测。

第三个不同点：它会给 CI 带来一个**真实的破坏风险**（见 §7.5）—— 如果启动路径改成先登录，`test-xv6.py` 往 shell 里发命令的方式会全部失效。这一点必须在设计阶段就解决，不能留到实现时才发现。

---

#### 2. 现况调研（逐项对着代码，已核对）

##### 2.1 进程侧

| 事实 | 位置 |
| --- | --- |
| `struct proc` **没有任何身份字段**（只有 pid、prio、pgid、信号相关） | `kernel/proc.h` |
| `kfork()` 是**逐字段复制**，所以加字段后必须显式决定继承规则 | `kernel/proc.c` |
| `kexec()` 只换地址空间，不清空 proc 主体 ⇒ uid 天然跨 exec 保留 | `kernel/exec.c` |
| `kkill()` **只比对 pid**，不检查调用者与目标的关系 | `kernel/proc.c` |
| `ksetprio()` 同样不检查 | `kernel/proc.c` |
| `init` 直接 fork + exec `sh`，**没有登录环节** | `user/init.c` |

##### 2.2 文件系统侧

| 事实 | 位置 |
| --- | --- |
| `struct dinode` = type/major/minor/nlink(4×short) + size(4) + `addrs[13]`（52 字节） = **恰好 64 字节** | `kernel/fs.h` |
| **硬约束**：`assert((BSIZE % sizeof(struct dinode)) == 0)` ⇒ sizeof(dinode) 必须整除 1024，只能是 64、128…**不能是 68/72** | `mkfs/mkfs.c:88` |
| `IPB = BSIZE / sizeof(dinode)` = 16（方案 A 下不变） | `kernel/fs.h` |
| 内存中的 `struct inode` 是 dinode 的副本，加字段要同步 | `kernel/file.h` |
| **权限检查点目前一个都没有**：`namei` 只按路径查找 | `kernel/fs.c` |
| `namei`/`nameiparent` 共 **8 个调用点**（exec、allocproc、link×2、unlink、create、open、chdir） | 见 §5.3 |
| `create()` 是唯一创建 inode 的地方，属主应在此确定 | `kernel/sysfile.c` |
| `mkfs` 用 `ialloc(T_FILE)` 写初始文件，属主与 mode 需在此确定 | `mkfs/mkfs.c:156` |
| 格式标识只有 `FSMAGIC`(0x10203040)，`fsinit()` 里不匹配即 `panic("invalid file system")` | `kernel/fs.h`、`kernel/fs.c` |
| `MAXFILE = (NDIRECT + NINDIRECT)` **从 NDIRECT 推导**，`usertests` 用的是符号 | `kernel/fs.h`、`user/usertests.c:593,613,3208` |

最后一条很重要：**调整 NDIRECT 不需要改动测试套件**。已逐行核对 `usertests.c`，它引用的是 `MAXFILE` 符号而非字面量。

##### 2.3 系统调用与用户态

- 编号到 **39**（`SYS_jobstate`），**下一个可用号是 40**。
- 39 个调用是：`fork exit wait pipe read kill exec fstat chdir dup getpid sbrk pause uptime open write mknod unlink link mkdir close sync psinfo freemem klog waitx fsinfo sysinfo setprio sigaction sigmask sigreturn signal killpg setpgid getpgid tcsetpgrp waitpg jobstate`。
- 新增共享头/结构要**同时登记三处**：`kernel/defs.h` 的 tag 前向声明、`user/user.h` 的 include、`user/usys.pl` 的 entry。前两处已经各踩过一次。
- `struct stat`（`kernel/stat.h`）是内核/用户共享结构，加字段会改**用户可见 ABI**。
- `struct psinfo` 目前是 **64 字节 × NPROC(64) = PGSIZE，零余量**；上次给 `ps` 加 prio 列用的是它原来的 `_pad`，**现在没有余量了**。

---

#### 3. 身份模型

##### 3.1 候选

| 模型 | 内容 | 评价 |
| --- | --- | --- |
| A | 只有 uid，权限只分 owner / other | 代码最少，但 `ls -l` 的 group 段没有意义，教学价值低 |
| **B（推荐）** | `uid` + `gid` + **9 位权限**，判定按 owner → group → other | 与 `ls -l` 的直觉一致；只多约 15 行判定代码 |
| C | 再加 setuid 位、补充组（supplementary groups）、`/etc/group` | **明确不做**：setuid 位是提权面，教学系统里收益低风险高；补充组要维护集合，复杂度不成比例 |

##### 3.2 模型 B 的精确边界（写清楚，避免实现时膨胀）

- **uid**：进程的实际身份，`fork` 继承，`exec` 保留。uid 0 = 特权（root）。
- **gid**：进程的主组。由 `login` 在降权时设置，之后普通进程改不动它；没有 setgid 位、没有补充组。
- **inode**：`uid`、`gid`、`mode`（9 个权限位有效）。
- **判定**：按 owner → group → other 选**唯一**一类，不做回退（见 §5.2 的说明，这是最容易写错的地方）。
- **没有** setuid/setgid 位、没有 sticky 位、没有 ACL、没有 capabilities、没有文件时间戳。
- **降权不可逆**：本模型只有「实际 uid」一个字段，没有 saved-uid，所以 setuid 到非 0 之后**无法再回到 root**。这是简化，也是安全的默认。

---

#### 4. 磁盘格式变更（本文最关键的决定）

给 inode 加身份需要额外 6 字节（uid + gid + mode 各 2 字节）。但 §2.2 那条 `assert` 决定了 `sizeof(dinode)` 必须整除 1024，**不能只加 6 字节**。两条可行路线：

##### 方案 A（推荐）：dinode 保持 64 字节，NDIRECT 12 → 10

```c
struct dinode {
  ushort type;               // 文件类型
  ushort mode;               // 权限位（低 9 位有效）      ← 新增
  ushort uid;                // 属主                      ← 新增
  ushort gid;                // 属组                      ← 新增
  ushort major;              // 设备号（仅 T_DEVICE）
  ushort minor;
  ushort nlink;
  ushort _pad;               // 显式填充：不用隐式对齐字节
  uint   size;
  uint   addrs[NDIRECT + 1]; // NDIRECT = 10 ⇒ 11×4 = 44
};
```

8 个 short = 16 字节，`size` 占 4 → 20，`addrs` 占 44 → **合计恰好 64**，`1024 % 64 == 0` 成立。

| 影响 | 变化 |
| --- | --- |
| `IPB` | 16（**不变**） |
| `ninodeblocks` | 13（**不变**） |
| `nmeta` | 47（**不变**） |
| 数据块 | 2353（**不变**） |
| 单文件上限 | 268 → 266 块，即 274,432 → 272,384 字节（**少 2 KB**） |

**推荐它的理由**：这一批真正的风险是「格式变更」本身，而方案 A 把变更限制在 **inode 的内容**，**磁盘布局一个字节都不动**。于是 `nmeta = sb.size − sb.nblocks` 的推导、`IPB`、`IBLOCK`、以及 README 里 `df` 的口径全部继续成立，对照与回滚都容易得多。2 KB 的上限损失由 `MAXFILE` 自动吸收，不改测试。

##### 方案 B：dinode 扩到 128 字节，NDIRECT 保持 12

`addrs[13]` 占 72 字节，再补 56 字节保留区到 128。`IPB` → 8，`ninodeblocks` 13 → **26**，`nmeta` 47 → **60**，数据块 2353 → **2340**。

好处是单文件上限不变，且留 64 字节余量给将来（时间戳、扩展字段）。代价是每个 inode 浪费 60 字节（200 个共 12 KB），且**布局真的变了**：README 的 `df` 口径与 `nmeta` 推导都要跟着改。

##### 兼容性策略（两个方案共用）

1. **改 `FSMAGIC`**（`0x10203040` → 新值），`mkfs` 写新值。
2. **`fsinit()` 的 panic 信息写清楚**，从 `panic("invalid file system")` 改成能一眼看出原因的话，例如「this image was built with an older inode format; rebuild with mkfs」。
3. **不提供自动迁移路径**。理由要说明白：本项目的唯一持久文件系统是每次构建由 `mkfs` 重新生成的 `fs.img`，没有需要跨格式保留的用户数据。迁移代码的复杂度换不来任何收益 —— 这是**明确的取舍，不是遗漏**。

---

#### 5. 接口定义（实施前冻结）

##### 5.1 新增系统调用（编号 40 起）

在原有 39 个之后**追加**，不重排任何既有编号。

| 号 | 名称 | 语义 | 权限 |
| --- | --- | --- | --- |
| 40 | `getuid()` | 返回调用者的 uid | 无 |
| 41 | `getgid()` | 返回调用者的 gid | 无 |
| 42 | `setuid(uid)` | 设置调用者的 uid | 仅当 uid 为 0，或目标值等于当前 uid；否则返回 -1 |
| 43 | `setgid(gid)` | 设置调用者的主组 | 同上 |
| 44 | `chmod(path, mode)` | 改权限位，返回前清掉非权限位 | 属主或 uid 0 |
| 45 | `chown(path, uid, gid)` | 改属主与属组 | **仅 uid 0**（普通用户不得赠送文件） |

`setgid` 单独成一个调用，而不是"组跟随用户"：若 `gid` 恒等于 `uid`，权限模型的 group 一档
就只会是 owner 档的副本，永远不可能授出 owner 没授出的权限 —— 那一档等于死代码。
两者都要改时**顺序是先 `setgid` 后 `setuid`**：`setuid` 到非 0 之后就再也改不动组了。

**认证不进内核**：`login` 以 root 运行，在用户态读账户文件、校验口令，然后调 `setuid()` 降权。内核只提供"降权"这一个原语，不理解口令。这样口令的存储与策略都在用户态，内核攻击面不增加。

##### 5.2 权限判定（放在 `kernel/fs.c`，只有一份）

```c
// acc: ACC_R(4) / ACC_W(2) / ACC_X(1), OR'ed; every requested bit must be granted.
int
perm_ok(struct inode *ip, struct cred cred, int acc)
{
  uint shift;

  if (cred.uid == 0)
    return (acc & ACC_X) == 0 || (ip->mode & 0111) != 0;

  if (cred.uid == ip->uid)
    shift = 6;
  else if (cred.gid == ip->gid)
    shift = 3;
  else
    shift = 0;

  return ((ip->mode >> shift) & acc) == acc;
}
```

**实施时改掉了冻结版的一处错误**：原稿写的是 `(ip->mode >> shift) & acc`，用 `&` 的
非零值当"允许"。单比特请求下两者等价，但 `sys_open` 会同时要 R 和 W（`O_RDWR`），
而 `&` 的含义是"至少有一位命中" —— 一个 `0400` 的文件能满足读写请求里"读"的那一位，
于是**写被静默放行**。判据必须是"每一位都被授出"，即 `== acc`。

`acc` 是掩码而不是单比特，也让 root 的分支写成了
`(acc & ACC_X) == 0 || (ip->mode & 0111) != 0`：root 无条件通过读写位，
但只要请求里含 X，就仍要看有没有任一 x 位。

两处语义要点，都必须写进注释：

1. **不回退**。只匹配最具体的那一类：属主命中就只看属主位。若写成「属主不通过再看 group、group 不通过再看 other」，一个被属主故意设成 `0600` 的文件会被同组或其他人读到 —— 这是经典错误，而且是**静默提权**。
2. **root 也要过执行位**。root 绕过读写，但执行一个没有任何 x 位的文件仍然应当被拒绝。这一条在本项目里有实际意义：`exec` 走的就是这条判定。

   实施时补了一条推论并写进了代码注释：**目录搜索（`namex` 的 x 检查）用同一条规则**，
   于是一个 x 位全清的目录对所有人（包括 root）都不可进入。代价是要靠父目录 `chmod`
   才能救回来 —— 而这条路是通的，因为抵达目录本身不需要进入它。选择"一条规则"而不是
   "文件和目录各一条"，是为了让安全判定的分支数最少。

##### 5.3 目录搜索权限与 `namei` 的签名

**目录语义**：读目录表（`ls`）要 `r`；**穿过目录**要 `x`。`namex()` 走每一级都要检查 `x`，这是最容易漏的一处 —— 漏了它，一个 `0700` 的目录仍然能被别人穿过并读到里面的文件。

`namei`/`nameiparent` 目前不接受身份参数，**8 个调用点**：

```
kernel/exec.c:42        namei(path)            调用者的身份
kernel/proc.c:302       namei("/")             userinit 中（实施时更正：不是 allocproc）⇒ root
kernel/sysfile.c:134    namei(old)             link
kernel/sysfile.c:156    nameiparent(new,...)   link
kernel/sysfile.c:214    nameiparent(path,...)  unlink
kernel/sysfile.c:265    nameiparent(path,...)  create
kernel/sysfile.c:351    namei(path)            open
kernel/sysfile.c:442    namei(path)            chdir
```

**（已实施）加一个 `struct cred { ushort uid, gid; }` 参数**，调用点用 `mycred()` 取。理由是「规则只有一份」这条项目原则 —— 把身份显式传进去，判定点在哪里、用的是谁的身份，读代码时一眼可见；而在函数内部偷偷 `myproc()` 会让 `namei` 变成一个隐式依赖全局状态、也因此难以单独验证的函数。代价就是上面这 8 处。

##### 5.4 用户可见的结构改动

| 结构 | 改动 | 影响面 |
| --- | --- | --- |
| `struct stat`（`kernel/stat.h`） | 加 `uint mode; uint uid; uint gid;` | 所有用 `stat` 的用户程序；`ls -l` 需要它 |
| `struct psinfo` | 加 `ushort uid; ushort gid;` | **零余量，必须改成跨两页的快照**（见下） |

`struct psinfo` 这一项要单独说明：它现在是 64×64 = 4096，**恰好一页，没有余量**，而上次加 prio 列已经用掉了原来的 `_pad`。加字段就必须把快照改成两页（`NPROC × 128 = 8192`）。这是一处已知护栏，改动本身很干净，但**必须成对修改内核侧与 `user/ps.c`**，否则用户态读到的会错位。

---

#### 6. 并发与不变式

| 项 | 规则 |
| --- | --- |
| `ip->uid/gid/mode` 的读写 | 归 `ip->lock`（sleeplock）。`perm_ok()` 在 `ilock` 保护下调用，不额外加锁 |
| 进程身份 | 归 `p->lock`。`setuid` 在 `p->lock` 下写；判定时读调用者自己的字段，不跨进程读 |
| `kkill`/`ksetprio` 的权限检查 | **必须在 `acquire(&p->lock)` 之后读目标 uid**，不能先放锁再比 —— 否则检查与动作之间目标可能已被 `freeproc()` 回收并复用给新进程 |
| 已打开的文件描述符 | **不在每次 read/write 时重新检查权限**。`open` 时的判定就是最终判定，之后改 mode 不影响已打开的描述符。这是 POSIX 行为，也是唯一能避免"检查与使用之间变量被改"的做法。要写进注释，否则看起来像漏了检查 |
| 锁序 | 不引入新的锁，不改变既有锁序 |

---

#### 7. 分批实施（每批可独立验证）

拆成五批，**每批结束时整个系统都必须能跑通既有回归**。关键在第一批只是加字段、第二批只是"所有人仍是 root"，所以到第三批权限真正生效之前，行为变化为零。

##### 7.1 批次 1：身份字段与身份系统调用（**不改磁盘格式**）

`struct proc` 加 `uid`/`gid`（默认 0）；`kfork()` 显式继承；新增 `getuid`/`getgid`/`setuid`/`setgid`；`user/id.c` 打印当前身份；`user/idtest.c` 自检下列规则。

**验收**：`idtest` 末行 `idtest: OK`；`id` 输出 `uid=0 gid=0`；完整 `usertests` 全过
（这一批不改行为，必须全过）。`idtest` 以 root 启动后 fork：子进程降权、父进程保持 root，
因为降权不可逆（§3.2），一个进程没法既降权又验权。它覆盖 12 条断言 —— fork 继承身份、
exec 保留身份（fork 一个孙进程去 `exec id`，把输出经管道读回后解析）、降权后无法回到 root、
无法转成别的身份、no-op 形式仍合法、越界值被拒、父进程不受子进程降权影响。

**这一节踩过的坑（写下来免得重犯）**：xv6 的 `&` 是**分隔符，不是连接符** —— `A & B` 是语法错误。
`parsecmd` 会把 `B` 判为 leftovers，打印 `leftovers: B` 然后 `panic("syntax")`；用户态 `panic` 就是
`fprintf + exit(1)`，于是 **shell 进程退出**，`init` 的循环再拉一个新的（屏幕上看起来像"系统重启"）。
要跑两条命令就写成两行，或用 `id ; id`。另外 shell **没有 `wait` 内建**（只有 `cd`/`jobs`/`fg`/`bg`），
`wait` 会被当作程序去 exec，报 `exec wait failed`。

##### 7.2 批次 2：磁盘格式与属主/权限位（**改格式，但所有人仍是 root**）

§4 的方案落地；`mkfs` 以 uid 0 写初始文件并设置 mode（可执行文件 0755、数据文件 0644，`/etc` 目录 0755）；`create()` 以调用者身份与 `0644`/`0755` 建 inode；`stat` 暴露 `mode`/`uid`/`gid`；新增 `chmod`/`chown`；`user/ls.c` 加 `-l`；新增 `user/whoami.c`。

**验收**：**既有全部测试仍然通过**（因为每个进程都是 root，判定恒真）—— 这一条是本批最重要的验收，它证明格式变更本身没有破坏任何东西；`ls -l` 输出的 mode 与属主正确；新文件属主等于创建者。

**已实施（第二步）**：`struct dinode` 增加 `mode`/`uid`/`gid`，`NDIRECT` 12 → 10 把三个 16 位字段
从同一 64 字节里腾出来（`sizeof(dinode)` 仍是 64，`mkfs` 的整除断言与 `IPB = 16` 都不变）；
`FSMAGIC` 换成 `0x10203041`，并保留旧值 `0x10203040` —— `fsinit()` 认出旧镜像时给的是
"用了旧 inode 格式，请重跑 mkfs" 而不是一句无信息量的 "invalid file system"；
`mkfs` 写初始文件的属主 0 与 mode（**以主机名里的前导 `_` 判断是不是程序**：`_cat` → 0755，
`README` → 0644，目录 0755 —— 用文件名而不是主机 stat，因为 drvfs 挂载把所有文件都报成 0777）；
`create()` 把新 inode 的属主设为调用者、mode 设为 0644（目录 0755）；`stati()` 暴露三个字段；
新增 `chmod`(44) / `chown`(45)；`ls -l` 打印 10 字符权限列 + 链接数 + 属主 + 大小；新增 `user/chmod.c`。

与计划的**两处偏离，都记在这里**：

1. **`user/whoami.c` 推迟到第五批**。计划写它时 `id` 还不存在；在没有账户/用户名的状态下，`whoami` 只能打印 uid，
   与 `id` 完全重复，白占镜像空间。第五批有名字之后再让它输出名字才有意义。
2. **多了一个 `user/chmod.c`**（计划只写了系统调用）。理由是本项目的一条硬规矩：
   改文件属性的调用如果 shell 里没有程序能碰，那这个接口就**无法验收**。`mkdir`/`ln`/`rm` 都是"程序 + 系统调用"的
   成对形式，`chmod` 照办；`chown` 只有 root 能用、且要等第五批有非 root 进程才测得出，所以暂留系统调用，
   由第三批的 `permtest` 覆盖。

**本地静态审查抓到的一个真 bug**：`ls -l` 的权限列渲染循环起点写成了 `i = 8`，实际检查的是 bit 10..2 而不是 8..0，
会把 `0644` 显示成 `--xr-x--x`。编译器不会报这种错（表达式合法），所以用同样的表达式在本地对 8 种已知 mode 做了单元核对，
全部吻合后才修。`chmod.c` 的八进制解析同样做了 12 例单元核对 —— 原来的宽松写法会让 `chmod 8 f` 静默变成 0，
等于一个手滑就清掉全部权限位，现在非八进制字符一律拒绝。

**未编译**：本机没有 RISC-V 工具链，以上全部只经过静态审查（`ci-check.py`：87 文件格式与静态检查全过）
与上述单元核对。

##### 7.3 批次 3：权限检查生效（**负向用例是重点**）

§5.2 的 `perm_ok()`、§5.3 的目录 `x` 检查、`open`/`exec`/`unlink`/`link`/`mkdir` 的检查；新增 `user/permtest.c`。

`permtest` 的形状值得先定下来：**它必须以 root 启动然后 fork** —— 子进程 `setuid(1001)` 降权后尝试越权操作，父进程保持 root 验证"该拒绝的确实被拒绝了"。降权不可逆（§3.2），所以测试不能在一个进程里既降权又验权。

**验收**：`permtest` 的每一项负向断言成立（读不到别人的 `0600` 文件、写不进别人的目录、穿不过 `0700` 的目录、执行不了没有 x 位的文件、不能 unlink 别人的文件）；`usertests` 在 root 下继续全过。

**已实施（第三步）**：`kernel/fs.h` 新增 `ACC_R/ACC_W/ACC_X`；`kernel/proc.h` 新增 `struct cred`；
`kernel/fs.c` 新增 `perm_ok()`，`namex()` 每一级目录都要过 x 检查，`namei`/`nameiparent` 增加 cred 参数；
`kernel/proc.c` 新增 `mycred()`；检查点落在 `sys_open`（按 `omode` 推出需要的位，`O_TRUNC` 也算写）、
`create`（只在新条目时才要父目录的 w）、`sys_link`/`sys_unlink`（父目录 w）、`sys_chdir`（目标目录 x）、
`kexec`（ACC_X）；新增 `user/permtest.c`，并把它与 `idtest` 一起加进 `test-xv6.py` 的 `DEDICATED`
—— **`idtest` 此前只在手工验证里跑过，CI 从未执行它**，这是顺手补上的一个覆盖漏洞。

`permtest` 实际是 23 条断言（root 侧 4 条、降权子进程 19 条），形状与上面预想的不同，值得说明：

- **正向用例不是装饰**。一个"什么都拒绝"的模型能通过全部负向断言，所以每条该成功的也写成断言
  （`0644` 可读、`0640` 且 gid 命中可读、属主自己的 `0600` 可读写、`0711` 目录可穿不可列）。
- **`0004` 是专门为"不回退"造的**：文件属主是测试身份、属主位为 0、`other` 位有读。
  正确实现按属主类判定 ⇒ 拒绝；写成"属主不通过就看 other"的实现会放行 ⇒ 断言立刻失败。
- **exec 的两种结局都要验**：成功的 exec 不会返回，所以 `want_exec()` 在一个孙进程里试，
  用退出码区分 —— 拒绝时是我们的 `exit(1)`，成功时是复制过去的 `echo` 退出 0。
  要一条"该成功"的 exec，就得有一个**模式可控的真程序**：镜像里的程序都属于系统，
  于是测试把 `/echo` 逐字节复制两份（`0644` 与 `0755`）到自己的目录里再 chmod。
- **降权前先 `setgid`**（§5.1 的顺序约束），并在降权后断言 `getuid/getgid` 真的变成了 1001 ——
  否则后面那一片"被拒绝"会因为身份没降下来而失败，且看不出原因。
- **开始时清理上一轮的残留**：`mkdir` 对已存在的目录报 -1，第二次运行会被误判成权限故障。

**编译期抓到的一个真错误（值得记下来）**：`kernel/exec.c` 用了 `fs.h` 里的 `ACC_X`，
却没有 include `fs.h`。GCC 的报错是 `'ACC_X' undeclared` —— **指着一个宏名，不指出缺哪个头**，
很容易去翻错文件。已给 `ccheck.py` 加了第 9 条检查：`.c` 用到的、由某个 `kernel/*.h` 唯一
定义的宏，必须在它的（传递）include 里。规则的两处边界是实测出来的：**只查 `.c`**
（头文件刻意依赖 include 顺序，例如 `kernel/proc.h` 用 `param.h` 的 `NCPU`），
且 include 要**传递**地看（用户程序经 `user/user.h` 拿到 `psinfo.h` 的 `PRIO_LOWEST`）、
按 basename 匹配（`mkfs` 的 `O_RDWR` 来自宿主的 `<fcntl.h>`）。收紧后全树 87 个文件
**只报这一处真 bug、零假阳性**，随后修掉。

##### 7.4 批次 4：特权操作与可见性边界

`kill`/`killpg`/`signal`/`setprio`/`setpgid`/`tcsetpgrp` 增加「同 uid 或 uid 0」检查；`mknod` 仅 uid 0；`klog`（`dmesg`）仅 uid 0；`psinfo` 加 uid（跨两页快照），`ps` 显示属主列。

**可见性边界的取法（需要拍板）**：本批推荐「**进程统计对所有身份可见，内核日志仅 root**」。理由是 `psinfo` 里只有 pid/sz/rss/次数这类数字，不含文件内容与命令行，公开它不泄漏隐私；而内核日志里有完整路径与设备信息，限制它是划算的。若要求「普通用户只看得到自己的进程」，那是同 uid 过滤，数据已经在了（uid 已进 `psinfo`），可以后续单独开一批。

**验收**：跨 uid 的 `kill`/`setprio` 被拒绝，同 uid 的允许；非 root 的 `dmesg` 被拒绝；`ps` 正确显示属主。

##### 7.5 批次 5：账户与登录（**含 CI 兼容风险，见下**）

`mkfs` 建立 `/etc` 目录与初始账户文件（格式 `name:uid:gid:hash`，mode **0600，仅 root 可读**）；用户态实现口令哈希与失败延迟；新增 `user/login.c`；`user/init.c` 改为先 fork `login`；新增 `user/passwd.c`（仅 root 可改）。

**这里有一个必须先解决的 CI 兼容问题。** `test-xv6.py` 与 `test-harness.py` 都是往 shell 里直接发命令的；若启动路径变成"先出现登录提示"，**全部测试会立刻失效**，而且失败形态会是"超时"而不是"断言失败"，很难定位。

**推荐解法：`init` 默认经过 `login`，但 root 账户的默认状态是「免密自动登录」。** 即账户文件里 root 的口令字段为特殊值（如 `*`）时，`login` 不做提示、直接 `setuid(0)` + `exec sh`。这样：

- 默认镜像的启动路径**与现在完全一致**，既有测试与 CI 不受影响；
- 登录流程本身是真实存在、可验证的 —— `permtest` 或专门的用例可以用一个带口令的普通账户走完整流程；
- 把 root 也要求口令，只需改 `mkfs` 写入的内容，不改代码。

**口令存储**：用户态无加密库，需自写一个小实现（盐 + 多轮哈希）。**必须诚实标注它的强度**：它能阻止"直接读文件看到明文口令"，但**不抗有决心的离线破解**。同时，账户文件是 0600、只有 root 能读，这是第一道防线。失败处理：连续失败按次数递增延迟（例如 1/2/4 秒），避免在线暴力猜测。

**明确不做**：用户自助改口令（那需要提权助手，而本批不实现 setuid 位）；`/etc/group` 与补充组；账号增删的管理工具（初始账户写在 `mkfs` 里）。

**验收**：错误口令不进入且延迟递增；两个不同 uid 的登录会话互不越权（A 读不到 B 的 `0600` 文件）；默认镜像启动后 shell 立即可用（CI 兼容）；`usertests` 与 `crash` 继续通过。

---

#### 8. 风险清单

| # | 风险 | 处理 |
| --- | --- | --- |
| 1 | 权限检查漏一处 ⇒ 静默越权 | 每个被检查的入口都要有**成对的负向用例**；判定收敛到唯一函数 `perm_ok()` |
| 2 | 磁盘格式改错 ⇒ 镜像读不出来 | §4 方案 A 保持布局不变；`FSMAGIC` 变更使旧镜像被明确拒绝而非误读 |
| 3 | `struct dinode` 大小不整除 1024 ⇒ `mkfs` 断言失败 | 已核算：方案 A 恰好 64 字节；实施后**必须**跑一次 `mkfs` 确认断言通过 |
| 4 | 改成登录后 CI 全部超时 | §7.5 的 root 免密默认；实施后必须实跑 `./tests/test-xv6.py usertests` 与 `crash` |
| 5 | `psinfo` 跨页改造漏改用户侧 ⇒ `ps` 读到错位数据 | 内核与 `user/ps.c` 成对修改，并在 `psinfo.h` 里写死一句注释说明页数 |
| 6 | `-Werror` 打回（尤其 macOS 的 riscv64-elf-gcc） | 新增的未使用变量、只写不读的变量会挂 macOS job；这是已踩过的坑 |
| 7 | 本机无编译器、无 qemu | **所有实现只能静态审查 + 交给用户在 WSL 验证**；`ci-check.py` 与 `ccheck.py` 是唯一防线，每被真实编译器打回一类错误就补一条检查 |

---

#### 9. 需要拍板的事项

| # | 事项 | 推荐取值 | 影响面 |
| --- | --- | --- | --- |
| D1 | 磁盘格式走方案 A 还是 B | **方案 A**（dinode 保持 64 字节，NDIRECT 12→10，布局不变，单文件上限 −2 KB） | 格式与文档口径；A 的回滚与对照成本明显更低 |
| D2 | 是否实现组语义 | **实现**（9 位 × owner/group/other），但只有一个主组、无补充组、无 setuid 位 | 约 15 行判定代码；不实现则 `ls -l` 的 group 段失去意义 |
| D3 | 启动是否默认经过 `login` | **经过，但 root 默认免密** | 直接决定 CI 是否继续可用；见 §7.5 |
| D4 | 进程统计的可见性边界 | **统计全公开 + 内核日志仅 root** | 若要"只看自己的进程"，数据已在 `psinfo` 里，可后续单开一批 |

---

#### 10. 明确不做（避免范围失控）

- setuid / setgid 位、sticky 位
- 补充组（supplementary groups）、`/etc/group`
- 文件时间戳、ACL、扩展属性
- 用户自助改口令（需要提权助手）
- 账号增删工具（初始账户写在 `mkfs`）
- 磁盘格式的自动迁移（见 §4，理由已说明）
- 用「输入用户名即切换身份」的任何形式的认证

---

#### 11. 实施中发现：2 MiB 镜像已经装不下

第一批新增的两个程序（`_id` 35 块 + `_idtest` 45 块 = 80 块）把镜像推过了临界点：CI 上 `make fs.img`
报 `balloc: first 1768 blocks have been allocated`，随后 `usertests` 的 `writebig` 需要
`MAXFILE`(268) + 1 个间接块 = **269 块**，而只剩 **232 块** ⇒ `balloc: out of blocks`、
`write big file failed i=231`。

按块算账（`FSSIZE 2000`，`nmeta 47` ⇒ 数据区 1953）：

| 项 | 块 |
| --- | --- |
| 37 个用户程序（含每个 >12 KB 文件的 1 个间接块） | 1647 |
| 镜像内 `README`（纯文本，不是 `README.md`） | 3 |
| 根目录 | 1 |
| 合计 / 余量 | 1651 / **302** |

本地余量 302 > 269，所以 WSL 全过；**CI 的编译器生成的二进制胖了 70 块**，余量掉到 232 < 269 才失败。
也就是说这一批**没有写错任何东西**，只是把原先仅 **43 块**的余量吃掉了 —— 而"能不能过"取决于编译器
产出的体积，这本身就是不安全的配置。

修法：`FSSIZE` 2000 → **2400**（数据区 2353，余量 702，约 2.6× `writebig` 的需求）。代价只是 `fs.img`
从 2.0 MB 变成 2.34 MB；`nbitmap`、日志块数、缓冲缓存都与 `FSSIZE` 无关，`fs.img` 也不进内存，
所以 README 里"扩大容量需同时评估日志、缓存和内存"那条约束这次不构成负担。

遗留：`README.md` 与 `docs/minios-roadmap.md` 里"约 2 MiB 文件系统"这句现在偏小（实际 2.34 MiB），
两份都是上游文件，未改。

<a id="batch13-plan"></a>

### 批次 13 计划：目录与容量的边界

日期：2026-10-06
评估基线：`5da427b7`（上游 `main`，阶段一至四与功能复查修复已完成）
依据：`docs/minios-roadmap.md` §6「文件系统」子项一（扩展容量与目录能力），以及 `README.md` §后续规划同一条目——其验收要点明确写了「**不能只调大 `FSSIZE`**」。

**本批次只做「把边界变成事实」，不改磁盘格式、不改既有语义、不放宽任何断言。**

#### 1. 目标与范围

目录与容量这套机制**已经能用**：目录可以跨多个块增长、磁盘满与 inode 耗尽都有既有用例。但它现在是**隐含行为**——上限是多少、到了上限报什么错、失败后留下什么状态，都要从代码里推。

本批次的目标是把这些变成**有测试、有文档、可复现**的显式契约，并修掉其中确实会 panic 的一处。范围限定在：

- 目录项的数量边界（跨块 → 跨间接块 → `MAXFILE` 上限）
- 三类容量耗尽的失败语义与失败后的状态（inode 耗尽、块耗尽、目录达上限）
- 名字长度边界的**别名效应**（已有用例钉住行为，本批次把后果写清楚并显式断言）

**不做**：VFS / 挂载 / `/proc` 伪文件系统（那是本方向的后续子项，需要新抽象）、`NINODES` / `FSSIZE` 的调整、磁盘格式变更、POSIX 目录接口（`readdir`）。

#### 2. 现况调研（逐条对当前代码，基线 `5da427b7`）

##### 2.1 数据结构的硬数字

| 项 | 值 | 出处 |
| --- | --- | --- |
| 目录项大小 | **16 字节**（`ushort inum` + `char name[14]`） | `kernel/fs.h` `struct dirent`；`mkfs` 有 `assert((BSIZE % sizeof(struct dirent)) == 0)`（`mkfs/mkfs.c:104`） |
| 每块目录项数 | **64**（1024 / 16） | 推导 |
| 名字上限 | **`DIRSIZ = 14`**，无 NUL 保证（见 2.3） | `kernel/fs.h` |
| 直接块 | **`NDIRECT = 10`** → 前 640 项 | `kernel/fs.h` |
| 间接块 | 1 个，`NINDIRECT = 256` 个块指针 → 第 **641** 项起走间接块 | `kernel/fs.c` `bmap()` |
| 单文件上限 | **`MAXFILE = 266` 块 = 272,384 字节** | `kernel/fs.h`；`kernel/fs.c:669` 在 `writei()` 里拒绝 `off + n > MAXFILE * BSIZE` |
| **目录项数上限** | **17,024 项**（272,384 / 16） | 推导；超界时 `writei` 返回 -1，`bmap` 的 `panic("bmap: out of range")` 不会触发（先被 `writei` 挡住） |
| 磁盘 inode 上限 | **200**（`NINODES`） | `mkfs/mkfs.c:24`；`ninodeblocks = 200 / IPB + 1 = 13`（`:43`），写进 `sb.ninodes`（`:117`） |
| 数据区 | 3,153 块（`FSSIZE 3200` − 元数据 47） | `kernel/param.h` |

**关键推论：目录项上限是可达的。** 目录项可以指向同一个 inode（硬链接），所以一个 inode 就能支撑上万条目——`usertests` 的 `bigdir` 用的正是这个办法。17,024 项只占 266 块，远小于 3,153 块的数据区，所以**先到瓶颈的是目录自身的 `MAXFILE`，不是磁盘**。

##### 2.2 目录在磁盘上就是一个普通文件

`dirlink()` 在目录末尾追加 16 字节（或复用 `inum == 0` 的空洞），走的是 `writei()` → `bmap()` 这条与普通文件相同的路径。因此目录的容量、多块增长、间接块都**复用**文件的那套机制，没有独立实现。

- `dirlookup()`（`kernel/fs.c:710`）线性扫描整个目录，每项一次 `readi()`；读不回来时 **`panic`**。
- `dirlink()`（`:745` 起）：先查重名 → 找空洞 → 追加；`writei` 失败返回 **-1**。
- `create()`（`kernel/sysfile.c:308` 起）在 `dirlink` 失败时跳 `fail:`，**回收刚分配的 inode**（`nlink = 0` → `iupdate` → `iunlockput`），返回 0；`open(O_CREATE)` 因此得到 -1。

##### 2.3 名字长度：截断而不是报错

`skipelem()`（`kernel/fs.c:781`）在提取路径元素时：`len >= DIRSIZ` 就 `memmove(name, s, DIRSIZ)`——**截断成 14 字节且不写 NUL**。

`usertests` 的 `fourteen` 已经把这条钉成了契约：

- `mkdir("123456789012345")`（15 字符）**必须成功**；
- 之后用 14 字符的 `"12345678901234"` 能打开它；
- 对已经因截断而存在的名字再 `mkdir` 必须失败。

⇒ **本批次不改这个语义**，改它会直接破坏既有断言。要做的只是把"15 字符以上的不同名字会在 14 字符处互相别名"这一后果写进文档并显式断言。

##### 2.4 现有覆盖（`usertests` 共 74 项，与本方向相关的）

| 用例 | 覆盖到什么 |
| --- | --- |
| `fourteen` | 名字截断语义（见 2.3） |
| `bigdir` | 单目录 **500** 项（= 8 块），经硬链接；创建与删除 |
| `diskfull` | 反复写 `MAXFILE` 大小的文件直到写失败，再验证此时目录操作的行为 |
| `outofinodes` | 持续创建直到 `open` 失败（约 200 个），再全部删除 |
| `bigfile` / `bigwrite` / `writebig` | 大文件读写；`writebig` 打到 `MAXFILE` 上限 |
| `linkoverflow` | `nlink` 达到 `NLINK_MAX`（32767）后的拒绝 |
| `createdelete` / `concreate` / `linktest` / `linkunlink` / `dirfile` / `subdir` / `rmdot` / `unlinkcwd` | 一般目录与链接语义 |
| `manywrites` / `partial_write` / `badwrite` / `truncate1-3` | 写入的部分失败与截断 |

**已经很好**：一般目录语义、磁盘满、inode 耗尽、大文件上限都有覆盖。

#### 3. 缺口

| 编号 | 缺口 | 证据 |
| --- | --- | --- |
| **G1** | 目录的**间接块路径与 `MAXFILE` 上限从没被测过**。`bigdir` 停在 500 项（8 块），而间接块从第 641 项才开始，上限是 17,024 项 | `bigdir` 源码 `enum { N = 500 }` |
| **G2** | 目录读不回来时 **`panic` 而不是返回错误**，有四个调用点：`dirlink`（`fs.c:745`）、`namex`（`:886`）、`sys_unlink`（`sysfile.c:252`）、`create`（`:308`）。一次坏数据 = 内核 panic | `panic("dirlookup read")` / `panic("dirlink read")` |
| **G3** | **失败语义不可区分且未文档化**：inode 耗尽、块耗尽、目录达上限、无写权限，用户态一律只看 `-1`（xv6 没有 errno）。失败后"目录是否仍一致、有没有留下半截目录项或漏掉的 inode"没有任何断言 | `create()` 的 `fail:` 只回收 inode |
| **G4** | 名字截断的**别名后果**没有显式断言（`fourteen` 只覆盖创建与可达，没有覆盖"两个 15 字符名字互相别名"） | `skipelem` `:794-795` |
| **G5** | `NINODES = 200` 偏小。（`outofinodes` 在 ~200 就失败。）但调大它会移动 `inodestart` / `bmapstart`，**属于磁盘布局变更**，需要 `FSMAGIC` 处理与旧镜像拒绝——**本批次不做** | `mkfs/mkfs.c:24` / `:43` |

#### 4. 冻结的接口与语义（本批次不动）

1. **磁盘格式不变**：`FSMAGIC`、`dinode`（64 字节）、`dirent`（16 字节）、`DIRSIZ`（14）、`NDIRECT`（10）全部保持。
2. **名字截断语义不变**（见 2.3），只补文档与断言。
3. **不改 `user/usertests.c`，不放宽既有断言**（上游 `AGENTS.md` 与路线图 §7 都写死）。
4. **不调 `FSSIZE` / `NINODES`**：前者调了也不是本子项的内容（上游明确"不能只调大 `FSSIZE`"），后者是布局变更。
5. **不改系统调用 ABI**：`create`/`dirlink` 的 -1 语义保持，不做 errno。G3 靠"文档 + 失败后状态断言"解决，不靠新增返回值。

#### 5. 分批计划

##### 13.1 事实化与自检（本批次主体）

新增 `user/fslimit.c`，接入 `Makefile` 的 `UPROGS`、`user/help.c` 的命令索引、`test-xv6.py` 的 `DEDICATED`（进单核/三核 CI）。断言分六组：

1. **跨块**：单目录 650 项——跨过 10 块边界（第 641 项起走间接块）。逐项确认可查找、可 `stat`。
2. **上限**：目录增长到 `MAXFILE` 项上限（17,024）时，下一次创建**干净失败**；此后**目录仍可读**（既有条目仍在、名字仍可解析）、**仍可删**（删除后能再次创建）。
3. **inode 耗尽**：持续创建直到 `open` 失败；确认失败是干净的（没有半截目录项），全部删除后**可以重新创建**（inode 被回收）。
4. **块耗尽**：填充数据块直到写失败；确认目录写入失败后目录仍一致。
5. **名字边界**：14 / 15 / 128 字符（`MAXPATH`）三处的行为；**显式断言别名**——两个仅在第 15 个字符处不同的名字会指向同一个目录项。
6. **失败后的一致性**：每一组之后用既有会计口径核对——`df` 的块数、`free` 的空闲页、以及"重新挂载（重启）后目录内容不变"。

**规模与耗时**：先测创建速率，再定第 2 组的做法。**实施后确认这个取舍比预想更硬**：`dirlink()` 的两次全目录扫描使代价为 O(n²)，17,024 项按既有用例外推是**小时**量级，放宽 `--timeout` 并不划算。第 1 组默认取 `n = 650`（下界 645）只保证越过直接块边界，上限改以「推导 + 实测速率」立论。详见 §9.2。

##### 13.2 硬化：目录不可读时返回错误而不是 panic（可选，需先确认收益）

把 `dirlookup` / `dirlink` 的 `panic` 改成可传播的错误，并让四个调用点各自处理（`namex` 返回 0 / `create` 走 `fail:` / `sys_unlink` 返回 -1 / `dirlink` 返回 -1）。

**诚实的前提**：用户态构造不出"大小不是 16 倍数、或有空洞读不回来"的目录，所以这一项**在客户机里无法写负向用例**——除非在宿主侧用 `mkfs` 造一个坏镜像（`test-harness.py` 已在做宿主侧的错误注入，可以扩展）。因此：

- 若扩展宿主坏镜像注入可行 ⇒ 做成有负向用例的硬化；
- 若不可行 ⇒ **只做代码审查与文档**，明确写成"已识别但未验证"的限制，不声称修好。

不做"改为 panic 以外但同样不可测"的改动。

##### 13.3 文档同步（与前两步同一批次提交）

- `README.md` §已知限制：补目录项上限（17,024）、间接块起点（641 项）、三类耗尽各自的表现，以及"名字截断 → 14 字符处别名"这一后果。
- `docs/minios-roadmap.md` §6「文件系统」行：把"扩展容量与目录能力"标记为进行中，并指向本计划的验收记录。
- 若 13.2 落地，另写一份阶段记录（沿用 `docs/functional-fixes-*.md` 的体例）。

#### 6. 验收矩阵

| 项 | 入口 | 单核 | 三核 |
| --- | --- | --- | --- |
| 新增自检 | `test-xv6.py dedicated`（`fslimit` 在 `DEDICATED` 里） | 必过 | 必过 |
| 更大规模（可选，手动） | `fslimit <n>`：`n` 越大越慢（O(n²)），超过单用例上限时须同时放宽 `--timeout` | — | — |
| 完整回归 | `test-xv6.py usertests` | 必过 | 必过 |
| 崩溃恢复 | `test-xv6.py crash` | 必过 | 必过 |
| 宿主错误路径 | `test-harness.py`（含 13.2 的坏镜像注入，若做） | 必过 | — |
| 格式关 | `make fmt && git diff --exit-code` | 必过 | — |
| macOS | CI 构建 | 必过 | — |

另外：**不改 `usertests.c`**；新增程序不得让镜像越过容量预算（`FSSIZE` 3200 / `writebig` 需 267 块，`mkfs` 只挡单文件不挡整体撑满）。

#### 7. 风险

| 风险 | 应对 |
| --- | --- |
| 17,024 项的自检在 QEMU 里过慢 | **已按实测处理**：`n = 700` 用 63.4 秒，收到 650 后 56.9 秒（对 120 秒上限 2.11×）；上限不做穷举，理由见 §9.2 |
| 上限测试留下大量垃圾占满镜像，影响后续用例 | 用例自清理（删除全部条目）；`dedicated` 每个用例都在新镜像上跑 |
| 13.2 的改动触碰四个调用点，可能引入回归 | 它是可选步；若做，必须先有负向用例，否则不做 |
| 把"已识别"写成"已修复" | 13.2 的每条结论都必须标明是否有用例支撑 |

#### 8. 明确不做

- VFS、挂载、`/proc` 伪文件系统（下一子项）
- `NINODES` / `FSSIZE` / `DIRSIZ` / `NDIRECT` 的调整
- 目录项缓存、哈希索引等性能优化（当前无性能指标要求）
- POSIX 目录接口（`readdir` / `opendir`）
- errno 或任何系统调用 ABI 变更

#### 9. 13.1 实施记录（2026-10-06）

新增 `user/fslimit.c`（529 行），接入 `Makefile` 的 `UPROGS`（44 → 45）、`user/help.c`（43 → 44 条，
字段数仍全为 6）与 `test-xv6.py` 的 `DEDICATED`（11 → 12）。程序自己清理所有造出来的东西，
每组之后用 `fsinfo()` / `sysinfo()` 核对，不以"看起来没坏"作结论。

用法：`fslimit [n]`，`n` 是第 1 组的目录项数，默认 **650**（下界 645）。默认值只要求越过直接块边界
（第 641 项），不追求接近上限——理由见 §9.2。

##### 9.1 六组的落实

| 组 | 实际做了什么 |
| --- | --- |
| 1 跨块 | 650 项硬链接；断言目录 `size` 精确等于 `(n+3)×16`、直接/间接边界两侧（第 636 / 637 项）与首尾都指向同一 inode、`nlink == n+1`；再断言**删除中间项后下一次 `link` 复用空洞、目录不增长**，最后整目录清空、计数回到基线 |
| 2 上限 | **偏离计划**，改为「推导 + 实测速率」，见 §9.2 |
| 3 inode 耗尽 | 持续创建到 `open` 失败；断言失败的**那个名字不存在**、再次创建仍失败、先前建的文件仍可用；全部删除后 `inodesfree` 不低于基线 |
| 4 块耗尽 | 填充到写失败；关键补充：先把被测目录**钉在整块边界**（`size == BSIZE`），否则"新条目失败"可能只是最后一块满了，而不是分配失败。填充后断言新条目被拒、目录大小不变、既有条目仍可解析；清空后 `blocksfree` 回到基线 |
| 5 名字边界 | 14 字符是普通名字；15 字符经 `O_APPEND` 写入后**从 14 字符原名读回 `QR`**，证明是同一个 inode；两个只在被截掉的第 15 个字符上不同的名字都指向它；13 字符是另一个文件；超出 `MAXPATH` 的路径被拒；再逐级**嵌套到路径上限**，断言最深可达长度与下一级被拒 |
| 6 一致性 | 块数与 inode 数用 `fsinfo()` 断言"不低于基线"（即无泄漏）；`sysinfo()` 的 `pages_live` 只打印不断言；**"重启后目录不变"没有在内核里做**，见 §9.3 |

##### 9.2 偏离一：上限（17,024）不做穷举，理由是可量的

`dirlink()` 先 `dirlookup()`（扫完整个目录判重名），再从头扫一次找空槽；没有空洞时两次都要扫到底。
于是建 `n` 个条目的代价是 **O(n²)**，不是 O(n)。

拿同一条代码路径上的既有用例做标尺：`usertests` 的 `bigdir` 建 500 项，而 `usertests` 整轮 74 项在
CI 里用 150–200 秒。按 O(n²) 外推，17,024 项是它的 `(17024/500)^2 ≈ 1,160` 倍——量级是**小时**。
为一个用例把 CI 拖成那样不划算，而它要证明的结论用算术就能确定。

所以第 2 组改成两件事：

- **算术断言**（`check_ceiling()`）：`sizeof(struct dirent) == 16`、每块 64 项、`MAXFILE == 266`、
  前 640 项走直接块、上限 **17,024** —— 全部从 `kernel/fs.h` 与 `kernel/param.h` 的宏**算出来**再比对，
  不是把 17024 抄进代码；
- **实测速率**：第 1 组用 `uptime()` 记下建 `n` 项所需 tick 并打印，供人对照外推。

⇒ **本批把"上限 17,024"记为推导值而非实测值**，`README.md` 的已知限制用同样的措辞。

顺带排除了一条本来会省事的捷径：`sys_open()` 明确拒绝以非 `O_RDONLY` 打开目录，所以不存在
"直接往目录 fd 里写字节把自己撑到上限"这条路，只能经 `dirlink` 逐条建。

##### 9.3 偏离二：第 6 组的"重启持久性"不在内核内测

xv6 没有 reboot 系统调用，客户机内无法重启自己。已有的覆盖是 `test-xv6.py` 的 `crash`（日志恢复）、
`test-stage3.py`（改密后重启仍生效），以及 `dedicated` 每个用例都在**全新镜像**上跑。本批不重复造这套。

##### 9.4 附带修正：行尾检查器的假设过期

`ccheck.py` 的行尾规则原本是"工作区是 CRLF，出现 LF 行即违规"。上游 `AGENTS.md` §3 改成
**仓库与工作区统一 LF**、本机 2026-10-06 已就地转换为纯 LF 之后，这条规则会把**整棵树**判为违规
（135 个跟踪文件全部报错）。已改为"出现 CRLF 行即违规"，并做了负向自测：CRLF 样本被点名、
纯 LF 样本通过。

##### 9.5 实测：CI 里的单用例用时（run `37440429859`，`linux (1)`，单核）

| 用例 | 秒 | 用例 | 秒 |
| --- | --- | --- | --- |
| `cowtest` | 1.5 | `permtest` | 2.6 |
| `kmemtest` | 1.5 | `privtest` | 2.9 |
| `waitxtest` | 2.0 | `mmaptest` | 5.3 |
| `cputest` | 5.5 | `mixstress` | 6.5 |
| `priotest` | 7.5 | `sigtest` | 2.8 |
| `idtest` | 1.4 | **`fslimit`** | **63.4** |

`dedicated` 这一步从 34 秒涨到 103 秒，多出来的几乎全是 `fslimit` 的 **63.4 秒**。

**事前估算是 15–35 秒，错了约 2 倍。** 所以按本项目已经用过一次的规矩——"面向 CI 的余量留 ≥ 2×"
（同样是它让 `FSSIZE` 从 2000 提到 2400）——把默认值收到 **`n = 650`**。实测两次：run `37441826428` **56.9 秒**、run `37442955201` **44.1 秒**
（同一条代码；这一轮 runner 整体快约 17%，`usertests` 也从 248 秒降到 208 秒）。
对 120 秒的单用例上限，取慢的那次是 **2.11 倍**。O(n²) 外推的 55 秒落在两次之间。

代价只是越过边界后少走 50 项，**不损失任何断言**：边界抽查点取的是第 636 / 637 项，与 `n` 无关。

按同一条 O(n²) 关系：`n = 1000` 约 130 秒，**会超过单用例上限**，必须同时放宽 `--timeout`。

##### 9.6 验收

用户在 WSL（`riscv64-linux-gnu-gcc` + qemu）复验通过（2026-10-06）：构建、`dedicated`（含 `fslimit`）、
`usertests`、`crash` 全部通过，`fslimit` 以 `fslimit: OK` 结束。

CI 侧两次运行都是三个 job 全 success：加 `fslimit` 那次 run `37440429859`，收到 `n = 650` 之后
run `37441826428`。因此本子项**不改磁盘格式、不改既有语义、不调 `FSSIZE`**，全套既有测试原样通过。
