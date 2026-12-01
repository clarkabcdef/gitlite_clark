# Gitlite 设计文档

本文件说明 Gitlite（SJTU CS1965 2026Fall Project 3）的整体设计：类的职责与关键成员、核心算法、持久化格式，以及主要边界情况的处理方式。

## 1. 总体结构

项目按"门面 → 领域类 → 基础设施"三层组织，依赖方向单一，下层不感知上层：

```
main.cpp                 参数校验与命令分发（评测接口，不可修改）
  └─ SomeObj             命令门面：解析参数、调用领域类、负责错误消息与退出
       ├─ Repository     仓库持久化：路径、HEAD、分支、标签、暂存区路径
       ├─ Commit         提交对象：快照、父引用、时间戳、消息、序列化
       ├─ ObjectStore    对象库：按内容 SHA-1 存取 blob 与 commit
       ├─ Index          暂存区：待添加 / 待删除，文本序列化
       ├─ Refs           revision 解析：标签 → 完整 id / id 前缀
       ├─ IgnoreMatcher  .gitliteignore 解释器
       ├─ CommitGraph    提交图：可达提交枚举、祖先集合、分割点
       ├─ DiffEngine     diff/show：按行 LCS 与 unified 格式输出
       └─ Merger         合并冲突：三行标记包裹的冲突文件内容
            └─ Utils    文件系统、SHA-1、目录遍历等底层工具
```

`SomeObj` 只做编排：命令的持久化细节全部封装在领域类中，命令层不直接读写 `.gitlite` 下的文件（仓库布局由 `Repository` 统一给出）。`.gitliteignore` 的解析集中在 `IgnoreMatcher`，`add / status / checkout / reset / merge` 都通过它判断忽略规则。

## 2. 各类的职责与关键成员

### Repository（静态工具类）

只负责"仓库状态存在哪里、怎么读写"，不包含业务规则：

| 成员 | 作用 |
| --- | --- |
| `getGitliteDir / path / indexPath / headPath / objectPath` | `.gitlite` 内部路径的统一构造 |
| `headsDirPath / tagsDirPath / branchRefPath / tagRefPath` | 分支与标签引用的目录与文件路径 |
| `initialized / createLayout` | 判断是否已初始化；创建目录骨架 |
| `readHeadRef / currentBranch / headCommit / writeHead` | HEAD 是符号引用 `ref: refs/heads/<分支>`，当前分支与头提交都从它解析 |
| `readRef / writeRef` | 引用文件读写（一个文件即一个 40 位提交 id） |
| `branchExists / branchCommit / writeBranchCommit / removeBranch / listBranches` | 本地分支的增删查 |
| `tagExists / tagCommit / writeTagCommit / listTags` | 标签的增删查 |

### Commit

`parents`（0/1/2 个父提交）、`timestamp`、`message`、`files`（文件名 → blob id 的有序 `std::map`）。

- `serialize()`：确定性文本格式（`std::map` 保证文件顺序固定，相同快照必得相同 id）。
- `parse()` / `load()`：从对象库读回并反序列化。
- `id()` = `sha1(serialize())`；`store()` 写入对象库。
- `formatEntry()`：`log` / `global-log` 的单条输出，合并提交自动多一行 `Merge: <p0 前7位> <p1 前7位>`。
- `formatDate()`：按本地时区输出 `EEE MMM dd HH:mm:ss yyyy Z`。

### ObjectStore

内容寻址存储：`put(content)` 返回 `sha1(content)` 并写入 `.gitlite/objects/<前2位>/<后38位>`，已存在则不重写；`get(id)` 读回原始字节；`listIds()` 枚举全部对象（`Refs` 做前缀匹配时使用）。blob 与 commit 共用同一对象库，靠内容头 `tree ` 区分提交对象。

### Index

`added`（文件名 → blob id）与 `removed`（文件名集合）。持久化为文本：

```
add <40位 blob id> <文件名>
remove <文件名>
```

`load()` 在文件缺失时返回空暂存区；`empty()` 同时考虑添加与删除两侧。

### Refs

`resolve(revision)` 的唯一入口：与标签名完全相同则按标签解析；否则在全部对象中按前缀匹配**提交对象**，多个匹配取 id 字典序最小者；无法解析返回空串。`checkout [revision] -- ...`、`reset`、`diff`、`show` 都走这一规则；`checkout [分支名]` 只查分支。

### CommitGraph

- `reachableCommits()`：以所有本地分支与标签为起点，沿全部父引用遍历、去重，按"时间降序、同时间 id 升序"排序，供 `global-log` 使用。
- `ancestorSet(id)`：迭代收集含自身的全部祖先。
- `mergeBase(A, B)`：先取 A 的祖先集合，再从 B 开始**广度优先**（父引用按存储顺序入队），第一个落在祖先集合中的提交即分割点。

### IgnoreMatcher

逐行解析 `.gitliteignore`：跳过空行与 `#` 注释；行首 `!` 表示反选；行首 `/` 只做锚定（本项目扁平目录下与无 `/` 等价）；`*` / `?` 通配，`\` 转义。匹配采用带回溯的单模式扫描，多条规则匹配时**最后一条生效**（用 `ignored = !negate` 依次覆盖）。

### DiffEngine

`printDiff(path, oldContent, oldExists, newContent, newExists)`：无差异（存在性一致且字节相同）时不输出；否则输出 `diff --gitlite a/<path> b/<path>`、`---`、`+++` 三行文件头（缺失一侧写 `/dev/null`），再输出 hunk。文件头之后即使没有任何行（空文件新增/删除）也不输出 hunk。

### Merger

`conflictContent(current, given)` 生成：

```
<<<<<<< HEAD
<当前分支内容>
=======
<给定分支内容>
>>>>>>>
```

分支中已删除的文件视为空内容（不产生额外空行）；内容不以换行结尾时先补一个换行；整个文件以 `>>>>>>>` 后的换行结束。

## 3. 核心算法

### 3.1 行级 LCS 与 unified diff

1. `splitLines` 只按 `\n` 切分：行文本保留行内的 `\r`（CRLF 与 LF 视为不同），`hasNewline` 记录该行是否以 `\n` 结尾。
2. 以"文本相同且末尾换行情况相同"为行相等，做 O(n·m) 的 LCS 动态规划；回溯时若删除旧行与添加新行能得到等长的 LCS，**优先删除旧行**，保证输出唯一。
3. 由编辑序列收集所有变更位置；每处变更前后各保留 3 行上下文，相邻变更之间未修改行数不超过 6 时并入同一 hunk。
4. hunk 头为 `@@ -旧起始,旧行数 +新起始,新行数 @@`：起始行由该位置之前旧/新文件已消费的行数 +1 得到；仅当某侧行数确实为 0 时起始行写 0（如空文件 → N 行输出 `@@ -0,0 +1,N @@`）。
5. 每条操作行加前缀（空格 / `-` / `+`）；若该行没有末尾换行，紧随其后输出 `\ No newline at end of file`。

### 3.2 合并与分割点

`mergeBase` 的结果只可能是三种情况之一：

- 分割点 = 给定分支头：给定分支是当前分支的祖先，直接提示，工作区不变；
- 分割点 = 当前分支头：快进，检查未跟踪文件后整体检出给定快照，移动分支指针；
- 否则：三方合并。对三方文件名并集中的每个路径，比较"是否有该文件 + blob id"来判断两边是否修改过：

| 当前分支 | 给定分支 | 处理 |
| --- | --- | --- |
| 未改 | 未改 | 保持现状，不触碰工作文件 |
| 改过 | 未改 | 保持当前版本 |
| 未改 | 改过 | 采用给定版本：有则写入并进入新快照，无则删除工作文件并从快照移除 |
| 改过 | 改过且结果相同 | 保持当前版本 |
| 改过 | 改过且结果不同 / 一方删除 | 冲突：写入 `Merger::conflictContent` 的结果并加入新快照 |

未跟踪挡路检查只针对本次实际会写入或删除的路径；被 ignore 的未跟踪文件允许覆盖。合并总会创建双父提交（消息 `Merged <given> into <current>.`），冲突时额外在终端输出 `Encountered a merge conflict.`。

### 3.3 checkout / reset

两者共用"检出快照"的逻辑：删除当前提交跟踪、目标不跟踪的工作文件；用目标版本覆盖目标跟踪的全部文件；清空暂存区。`checkout [分支]` 另外改写 HEAD，`reset` 则把当前分支指针移动到目标提交。未跟踪挡路检查同样只覆盖目标提交将写入的路径，且放行已暂存添加与已忽略的文件。

## 4. 持久化设计

`.gitlite` 目录布局：

```
.gitlite/
├── HEAD                     # "ref: refs/heads/master"
├── index                    # 暂存区（文本）
├── objects/<xx>/<yyyy...>   # 对象库：文件名即内容 SHA-1
└── refs/
    ├── heads/<分支名>       # 分支头提交 id
    └── tags/<标签名>        # 标签目标提交 id
```

- **对象库**：blob 与 commit 都是"内容 → SHA-1 → 文件"，路径由 `Repository::objectPath` 统一生成。对象文件内容就是原始字节，不额外加头部；提交对象可由内容首行 `tree <数量>` 识别，`Refs` 与 `listIds` 依赖这一点。
- **提交序列化**：

  ```
  tree <文件数>
  <blob id> <文件名>        # 每行一个，按文件名字典序
  ...
  parent <父提交 id>        # 0、1 或 2 行
  <Unix 时间戳>
  （空行）
  <提交消息>
  ```

  顺序完全确定，因此相同快照、父提交、时间戳与消息必然得到相同 id。`init` 创建的初始提交（时间戳 0、消息 `initial commit`、空快照、无父提交）在所有仓库中 id 相同，为提交图提供共同根节点。
- **暂存区**：`add <blob id> <文件名>` 与 `remove <文件名>` 两种行，`std::map` / `std::set` 保证有序写出，便于阅读与调试。
- **引用**：HEAD 是符号引用；分支与标签各存一个文件，内容为一行 40 位提交 id。标签与分支属于不同命名空间，可以同名。

## 5. 主要边界情况

- **CRLF 与末尾换行**：diff 只把 `\n` 当行结束符，行内 `\r` 原样保留；末尾只有 `\r` 也算没有换行，需要输出 `\ No newline at end of file`。
- **空文件**：新增/删除空文件仍输出三行文件头、不输出 hunk；空 ↔ N 行时对应一侧行数与起始行写 0。
- **忽略规则**：最后匹配规则优先；已被跟踪或已暂存的文件不受 ignore 影响；`status` 中"暂存删除后又被重建"的文件即使匹配 ignore 也显示为未跟踪。
- **错误检查顺序**：`merge` 依次检查"暂存区非空 → 分支不存在 → 与自身合并 → 未跟踪挡路"；`rm-branch` 先查存在性再查是否为当前分支；`checkout`/`reset` 的所有错误都在修改工作目录之前判定。
- **revision 解析**：标签名优先；前缀匹配只认提交对象，多重匹配取字典序最小。

## 6. 构建与测试

```bash
rm -rf build && cmake -B build && cmake --build build   # 产物 build/gitlite，并自动复制为仓库根目录的 code
cd testing && python3 tester.py samples/*.in            # 本地全量 77 个测试点
```

当前实现通过全部 Basic（Subtask 1–5 与 Complement）测试点，以及 Bonus-2 `diff + show` 的全部测试点；Bonus-1 `remote` 未实现（Bonus 取两类的较高值，不影响得分）。
