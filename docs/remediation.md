# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！
# 仅做漏洞研究，请勿用于真实比赛！！！

# 统一修复建议

> 按优先级排列。每条给出问题、修改方案与覆盖的漏洞编号。修复后建议用 `evidence/` 中的反汇编与实测方法回归验证。
>
> **可执行修复代码**（LD_PRELOAD 加固层、安全判分器、源码级 diff）见 [fix/README.md](../fix/README.md)。

## P0 — 立即修复（可导致 root 提权）

### 1. 修复降权时序（V-01）

**问题**：`runUnderCtrl`（0x74a20）先 `seteuid(60000)`，后 `setuid(60000)`。Linux 语义下 `setuid` 作用于全部三组 id，但 `seteuid` 在前已把 euid 改成 60000，调用 `setuid(60000)` 时 euid 已非 0，**无法设置 suid**，`suid` 保持 0；父进程（评测器）以 root 运行时，`fork` 出来的子进程 `ruid=0, suid=0`；以普通用户运行时（实际部署），四个调用全部 `EPERM`，选手与评测器同 uid（见 [V-01 部署前提](vulnerabilities/V-01-setuid-order.md)）。

**修复**：

```c
/* 启动时立即 drop，且三组一起 drop */
setgroups(0, NULL);           /* 清空附加组 */
setgid(60000);
setuid(60000);                /* 原子设置 ruid/euid/suid 全部为 60000 */
/* 若评测器自身需要 root（绑定端口等），改 defer 到 fork 后在子进程内做，
   且用 prctl(PR_SET_NO_NEW_PRIVS, 1) 防提权 */
```

要点：**必须在 fork 的子进程内、以 euid=0 身份做完整 drop**；`seteuid` 不能替代 `setuid`。修复后 `setuid(0)` 在选手程序内失败（EPERM）。

### 2. 评测进程放入独立隔离环境（V-02、V-04、V-05、V-06、V-15、V-17）

**问题**：选手程序与评测器同属一个会话、同一文件系统命名空间、同一进程组；选手可读答案、替换 filter、杀父进程、用 `prctl` 逃离监管、读 `/proc` 窥探。

**修复**（按投入从低到高）：

1. **独立受限用户 + 文件权限**：答案文件 `0400` 且属 root；filter 副本只读且属 root；工作目录属 60000 用户。
2. **进程组隔离**：子进程 `setpgid(0,0)`，父进程用 `PR_SET_PDEATHSIG` 保活；评测器对子进程组发信号前先 `kill(-pgid)`。
3. **namespace + seccomp**：`unshare(CLONE_NEWPID|CLONE_NEWNS|CLONE_NEWNET)` + `chroot` 到工作目录；seccomp 白名单禁止 `ptrace`、`kill`、`setuid` 之外的提权调用。
4. **容器**：Docker/runsc 每次评测一个容器，`--network=none --read-only`，答案以只读挂载。

## P1 — 高优先级

### 3. `system()` 全部改为 `execve`（V-12、V-19、V-23、V-25）

**问题**：`system()` 以 shell 解析模板字符串，选手 ID/题目 ID/目录名/文件名等可控字段未转义。`system()` 同时受 `SHELLOPTS`、`PATH` 影响。

**修复**：

```c
/* 例：编译命令 */
char *argv[] = { "/usr/bin/gcc", "-O2", "-o", out_path, in_path, NULL };
posix_spawn(&pid, "/usr/bin/gcc", NULL, NULL, argv, environ);

/* 例：拷贝 */
char *argv[] = { "/bin/cp", "-f", src, dst, NULL };
```

- 若必须用 shell：**单引号包裹并转义内部单引号**（`'` → `'\''`），且用 `execvp` 直接执行固定 shell（`/bin/sh -c <escaped>`）。
- 文件名白名单 `[A-Za-z0-9_-]{1,64}`。

### 4. 评测流程加固（V-32、V-33、V-34，新增）

| 问题 | 修复 |
|---|---|
| 路径缓冲溢出（V-32） | 拼接前校验长度；`snprintf`/动态分配，禁止固定 1024 栈缓冲 |
| 玩家名注入（V-33） | 名单导入白名单过滤；**禁止数据进 `system()`**，改 `posix_spawn`/`execve` 参数数组 |
| 清理目录（V-34） | `getHome()` 规范化并限制白名单根；`lstat` 拒绝符号链接；只清理本次评测子目录；`fchdir` + `O_NOFOLLOW` |

### 5. 判分器加固（V-26、V-27、V-28、V-29、V-30、V-31）

| 问题 | 修复 |
|---|---|
| NaN 绕过（V-26） | 解析后 `isfinite()` 校验；比较改 `if (fabs(a-b) > eps) fail;`（NaN 在 `>` 中为真，判错） |
| eps 过大（V-27） | eps 按题目配置，精确题用 `fabs(a-b) < 1e-9` |
| 类型混淆（V-28） | 统一 `%lf` + `fabs` 浮点比较，删除位模式整数差 |
| 整数截断（V-29） | `strtoll` + 范围校验，拒绝越界 |
| FIFO 阻塞（V-30） | `open(O_RDONLY\|O_NOFOLLOW\|O_NONBLOCK)` + `fstat` 校验 `S_ISREG`；filter 调用加超时 |
| 默认值 -1（V-31） | 变量初值改哨兵（`INT_MIN`/`NAN`）；**检查 `fscanf` 返回值，失败即判错**；空文件/无输出判错 |

**通用**：filter 加 `alarm(TIMEOUT)`，超时判错并 `_exit`；输出文件在读取前校验大小上限（如 10 MB）。

### 6. 资源限制补全（V-14、V-16、V-20、V-21）

- 父进程 `setrlimit(RLIMIT_CPU, ...)` 失效——超时应在**子进程**内设置（`alarm`/`RLIMIT_CPU` 在 fork 后）。
- 补 `RLIMIT_AS`（地址空间，如 1 GB）、`RLIMIT_FSIZE`（如 200 MB）、`RLIMIT_NPROC`（如 64）、`RLIMIT_NOFILE`（如 256）、`RLIMIT_CORE=0`、`RLIMIT_STACK`。
- 编译阶段也设超时与 `RLIMIT_CPU`（V-21）。

## P2 — 中优先级

### 7. 保护 filter 与分数文件（V-03、V-04、V-07、V-11、V-18）

- filter 副本放只读目录（root 所有，`0555`），或每次从只读源重新拷贝并 `md5sum` 校验。
- `<task>.out` 用 `O_CREAT|O_EXCL|O_NOFOLLOW` 打开；读取时 `fstat` 校验常规文件。
- 分数文件 `/tmp/_eval.score` 改用户私有目录（`mkdtemp` + `chmod 0700`），名字随机化，读取前 `fstat` 校验。
- `readscorefile`（0x74fd0）改 `fgets(buf, sizeof buf, f)`，禁止无界 `%s`（V-11）。
- `memcpy`/`sprintf` 全部换 `snprintf`（V-18）。

### 8. 网络与 FTP 加固（V-08、V-08b、V-09、V-10、V-13、V-22）

- `ParsePasvReply`（0x78380）用 `strtok` 逐段解析，避免 `sscanf` 溢出（V-08）；补 NULL 检查（V-08b）。
- FTP 列表用 `strtokenize` 有界拷贝（V-10）。
- 配置 FTP 时强制 FTPS/SSH 或本地文件模式；明文凭据不落盘（V-13）。
- 所有 `popen()` 命令用 `execve` 参数数组（V-22）。

### 9. 工程与健壮性（V-20、V-24）

- 全局变量 `taskNumber` 等共享状态：`sampletest` 每测试点重新初始化，或改 `task_local`。
- 评测使用独立临时目录（`mkdtemp`），结束后整体删除；评测前校验工作目录为空（V-24）。

---

## 回归验证脚本

修复后建议：

```sh
# 1. 35 条漏洞的 PoC 均失败（判错/无法提权/卡死）
for p in poc/*.sh; do sh "$p"; done

# 2. 正常提交仍判对
g++ -O2 -o ok ok.cpp && ./filter/mlmn_float_1e in.txt ok_out.txt ans.txt
cat /tmp/_eval.score    # Right output!!! / 10

# 3. 反汇编确认降权顺序
objdump -d arbiter_local | grep -A2 -B2 seteuid
```
