# uCore RISC-V 操作系统实验

本仓库记录 2026 年 uCore 的六次实验。从最小内核启动开始，逐步实现物理内存管理、异常与中断处理、内核线程、用户进程和 CPU 调度。每个实验目录都保留了该阶段的源码和报告，可以独立编译运行。

## 实验导航

点击实验名称查看源码。以下命令均在**仓库根目录**的 WSL 或 Linux 终端执行，`qemu` 目标会先编译所需文件。

| 实验 | 主要内容 | 实验报告 | 启动命令 |
| --- | --- | --- | --- |
| [Lab 1 · 最小可执行内核](lab1/) | 跟踪 OpenSBI 到内核入口的启动过程，实现控制台输出，用 GDB 验证入口地址 | [报告](lab1/实验报告.md) | `make -C lab1 qemu` |
| [Lab 2 · 物理内存和页表](lab2/code/) | 初始化物理页，比较 First Fit、Best Fit 和 Buddy，验证 SLUB 与页表映射 | [报告](lab2/实验报告.md) | `make -C lab2 qemu` |
| [Lab 3 · 中断与异常](lab3/) | 保存和恢复 Trap 上下文，处理断点、非法指令与周期性时钟中断 | [报告](lab3/实验报告.md) | `make -C lab3 qemu` |
| [Lab 4 · 进程管理](lab4/) | 管理 Sv39 页表，创建 idle 和 init 内核线程，完成调度与上下文切换 | [报告](lab4/实验报告.md) | `make -C lab4 qemu` |
| [Lab 5 · 用户程序](lab5/) | 装载 ELF，进入用户态，实现系统调用、进程创建与回收、写时复制（COW） | [报告](lab5/实验报告.md) | `make -C lab5 qemu` |
| [Lab 6 · 进程调度](lab6/) | 实现时间片轮转（RR）和 Stride，比较 FIFO、SJF 与简化 CFS 的调度表现 | [报告](lab6/实验报告.md) | `make -C lab6 qemu` |

## 环境与首次运行

六个实验均在 WSL Ubuntu、RISC-V GCC 15.1.0 和 QEMU 4.1.1 上验证过。构建需要 GNU Make 和 RISC-V 交叉工具链，调试与评分还会用到交叉 GDB、Python 3 和 `bc`。Lab 4–6 也验证过 QEMU 10.2.1。

如果工具尚未加入 `PATH`，可按实际安装位置调整第一行。使用两个终端调试时，请在两边设置相同的工具路径。

```bash
export PATH="$HOME/riscv-elf-toolchains/bin:/opt/qemu-4.1.1/bin:$PATH"
riscv64-unknown-elf-gcc --version
riscv64-unknown-elf-gdb --version
qemu-system-riscv64 --version
```

Lab 1 默认使用 `/opt/qemu-4.1.1/bin/qemu-system-riscv64`，Lab 2 的评分脚本也默认查找该路径。安装位置不同时，可参照 [Lab 1 配置示例](lab1/Makefile.local.example) 和 [Lab 2 配置示例](lab2/Makefile.local.example)，在对应目录创建 `Makefile.local`。个人配置由 Git 忽略。

第一次运行可从 Lab 1 开始。以下三条命令分别用于编译、启动和清理，换成其他实验目录即可复用。

```bash
make -C lab1
make -C lab1 qemu
# 退出 QEMU 后，如需清理构建产物再执行
make -C lab1 clean
```

看到 `(THU.CST) os is loading ...` 表示 Lab 1 已进入内核。Lab 1 和 Lab 2 完成输出后会继续等待，按 **Ctrl+A**，松开后按小写 **x** 退出 QEMU。

## 运行现象与评分

下表列出默认启动时的观察点和本仓库的实测结果。评分命令请逐个运行，避免多个调试会话同时占用 1234 端口。

| 实验 | 默认运行时的观察点 | 验证方式 | 实测结果 |
| --- | --- | --- | --- |
| Lab 1 | 内核打印启动信息后进入循环 | 用 GDB 跟踪 `kern_entry` 和 `kern_init` | 启动通过 |
| Lab 2 | 默认使用 Buddy，随后完成 SLUB 自检 | `make -C lab2 grade` | Best Fit 独立配置 20/20 |
| Lab 3 | 每 100 个 tick 打印一次，打印 10 次后关机 | `make -C lab3 grade` | 100/100 |
| Lab 4 | `initproc` 输出 `Hello world!!` 后进入调试监视器 | `make -C lab4 grade` | 30/30 |
| Lab 5 | 默认运行 `exit`，输出 `exit pass.` 和 `init check memory pass.` | `make -C lab5 grade` | 130/130 |
| Lab 6 | 默认使用 Stride 运行 `priority`，输出各子进程计数和 `sched result` | `make -C lab6 grade` | 60/60 |

- **Lab 2** 的源码在 `lab2/code/`，统一从 `lab2/` 的 Makefile 启动。`make -C lab2 grade-original` 使用默认 Buddy 和原评分规则，实测 10/20。`grade` 和 `verify` 会更新 `lab2/validation/` 中的本地记录。两种配置的区别见 [Lab 2 运行说明](lab2/README.md)。
- **Lab 4** 的 `do_exit()` 仍是占位实现，因此输出 `process exit!!.` 后会进入监视器。完整的进程退出和回收在 Lab 5 实现。
- **Lab 6** 的短测只运行约 2 秒，取整后的比例会随运行时序变化。比较长期 CPU 份额时，可运行下方的调度对比脚本，查看 15 秒负载和 15,000 次调度的统计。

## 调试与专项测试

以 Lab 1 为例，在第一个终端执行 `make -C lab1 debug`，让 QEMU 暂停等待连接。在第二个终端执行 `make -C lab1 gdb`，再在 GDB 中输入以下命令。

```gdb
break kern_entry
break kern_init
continue
```

第一次 `continue` 会停在 `kern_entry`（`0x80200000`），此时内核即将设置栈指针。再次输入 `continue`，即可在 `kern_init` 观察 BSS 清零。其他实验同样支持 `debug` 和 `gdb` 目标。

### 专项测试命令

| 目的 | 命令 |
| --- | --- |
| 检查 Lab 2 的多种内存容量和分配器 | `make -C lab2 verify` |
| 验证 Lab 5 写时复制、跨页写回和只读页保护 | `make -C lab5 run-nox-cowtest` |
| 在 Lab 6 切换到 RR 并运行同一组进程 | `make -C lab6 qemu SCHED=rr` |
| 在 RR 下运行 Lab 6 评分 | `make -C lab6 grade SCHED=rr` |
| [比较五种调度策略](lab6/tests/compare.sh) | `sh lab6/tests/compare.sh` |
| [用 Lab 5 的测试验证 Lab 6 内核](lab6/tests/lab5.sh) | `sh lab6/tests/lab5.sh` |

两个 Lab 6 脚本都在临时副本中运行。跨实验回归脚本会读取相邻的 `lab5/` 目录，先运行 COW 测试，再执行 Lab 5 的 13 组课程检查，实测 130/130。

## 实验衔接与验证记录

Lab 3 从本仓库的 Lab 2 迁入物理内存管理，在此基础上增加 Trap 处理。Lab 4 建立内核线程和切换机制，Lab 5 加入独立用户地址空间与进程生命周期管理。Lab 6 复用这些机制，将就绪队列和调度策略分离，时钟中断通过统一接口驱动抢占。

- [Lab 2 内存管理验证记录](lab2/validation/2026-10-25/README.md)
- [Lab 3 迁移说明](lab3/README.md) · [Trap 验证记录](lab3/validation/trap/README.md) · [往年参考实现审查](reviews/lab3-reference-review.md)
- [Lab 4 运行与评分记录](lab4/实验报告.md#验证记录) · [Lab 6 运行与评分记录](lab6/实验报告.md#验证记录)
