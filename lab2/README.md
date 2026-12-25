# Lab2：物理内存和页表

- [实验报告.md](实验报告.md)：按实验一模板组织，含分工表、思考题、Challenge、GDB 和测试截图。
- [提示词索引](report/prompt.md) · [GDB 实操](report/gdb_test_1.md) · [SLUB 设计](report/slub_design.md)。
- [验证证据](validation/2026-10-25/README.md)。

`code/` 为源码，`report/` 为提示词、图片及原始记录，`support/` 为复现脚本；正式报告只保留本目录的中文文件。

## 运行

在仓库根目录的 WSL 终端执行：

```bash
cd lab2
make
make qemu
```

QEMU 退出：Ctrl+A，松开后按小写 x。也可在根目录使用 `make -C lab2 qemu`。

本机工具路径可写入 `Makefile.local`，示例见 [Makefile.local.example](Makefile.local.example)。用 VS Code 单独打开 `lab2/` 时，构建、启动和调试任务通过本目录的 Makefile 读取本机设置。编辑器使用 PATH 中的 `riscv64-unknown-elf-gcc` 和 `gdb-multiarch`。打开整个仓库时可使用根目录的调试配置。

## 验证与调试

以下命令在 `lab2/` 执行：

| 命令 | 作用 |
| --- | --- |
| `make verify` | 三种 RAM 启动、三分配器专项及两种评分 |
| `make grade` | 独立 Best Fit 调试配置评分，实测 20/20 |
| `make grade-original` | 原版默认 Buddy 评分，实测 10/20 |
| `make trace` | 采集页表及 TLB 调试记录 |
| `make audit-page-init` | 六种初始化输入验证 |
| `make audit-allocators` | 复现 First Fit 两处已知尾插错误；Best Fit/Buddy 同例通过 |
| `make check-preservation` | 校验搭档源码和原测试未变 |

手动调试时，两个 WSL 终端分别执行 `make debug`、`make gdb`。

## 文件校验

`make check-preservation` 逐项检查 72 个文件。其中 67 个沿用[原始清单](validation/2026-10-25/partner-source-manifest.json)的 SHA-256，4 个 VS Code 配置和 `code/Makefile` 使用[校验脚本](support/verify_partner.py)中固定的通用配置摘要。修改个人路径请使用 Git 忽略的 `Makefile.local`。历史调试记录和验证附件保留采集时的路径。

## 当前状态

默认使用 Buddy。以搭档 `lab2` 分支 `1444f66` 为基线，`code/` 中 42 个文件保持原样，`code/Makefile` 仅将 QEMU 默认路径改为从 PATH 查找。报告及运行入口更新在 `main`，分工已填写，两人均使用 Codex / GPT-6.1。

已知边界：Best Fit 阶段切换未保存独立记录，当前默认 Buddy、独立 Best Fit 验证通过；原课程 First Fit 存在两处尾插缺陷，保留原码；报告格式采用实验一同款模板。详情集中在实验报告第五节。`audit-allocators` 零退出表示预期缺陷复现成功，不能解释为实现没有缺陷。
