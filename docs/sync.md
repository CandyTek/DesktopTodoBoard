# WebDAV v1

[简体中文操作说明](guide_zh.md#webdav-同步) · [English setup](guide.md#webdav-sync)

## 数据范围与恢复

本地可读的导入和备份格式是 UTF-8 的 `board.json`。云端的专用目录存放小索引、快照和增量文件，供应用维护。传输使用 HTTPS。拥有目录读取权限的人能看到待办内容，旧补丁和服务端历史版本中也可能留有已删除内容。请勿分享目录、凭据、同步缓存或包含私人任务的备份。

- 首次使用建议先同步主设备，再接入其他设备。同名工作区会尝试关联，同一工作区中内容和标记都相同的旧任务按出现次数匹配。完成首次同步后，应用依靠稳定 ID 识别任务。
- 每次同步都先保留本机已保存的修改。同步期间新增或编辑的内容会再次与结果合并。断网时可以继续使用本机清单。手动模式下，下次点击「立即同步」发送待处理的修改。
- 一般删除会将任务移至工作区回收站，保留最近 20 条。工作区删除和永久移除优先于并发编辑。两台设备独立改写同一条正文时会尽量保留两个版本。重命名冲突或同时移动同一条时，以最后成功发布的相应字段为准。
- 登录失败时先检查应用密码、目录权限和 HTTPS 地址。限流时等待自动重试或稍后手动操作。若提示 ETag 无效，请使用能执行条件写入的服务端。
- 如果两端数据出现异常，先暂停自动同步，分别保留本地 JSON。云端索引或必要补丁缺失时，客户端会停止合并。先从服务端历史版本恢复同一批文件，或选定一份正确清单，同步到新建的空目录，确认无误后再逐台连接其他设备。重连会执行合并，其他设备保留的旧记录可能重新出现。
- Windows 外部编辑后请先按 F5。Android 导入备份会创建新工作区，不覆盖当前记录。请勿直接修改云端索引，或把工作目录整个放入另一个文件同步软件。

## Files and transport

The implementations in `src/sync.cpp` and `android/app/src/main/java/com/candytek/todoboard/Delta.java` share this format. The local board and exported JSON are distinct from the wire format. Authentication uses Basic over HTTPS with redirects disabled. An empty installation needs permission to create a collection, GET, PUT, MOVE with `Overwrite: F`, and DELETE for cleanup. Subsequent writes require a strong ETag and a server that enforces `If-Match`. A server that silently ignores conditions cannot guarantee safe concurrent updates.

Identifiers are 32 lowercase hexadecimal characters. All paths below are relative to the configured dedicated folder.

| Path | Meaning |
| --- | --- |
| `head.dtb` | UTF-8 line `DTB1 <generation> [<patch> ...]\n` with 1–32 distinct IDs separated by single spaces |
| `dtb-<generation>/base.json` | Immutable snapshot, applied to an empty map |
| `dtb-<generation>/<patch>.json` | Immutable changes to apply in manifest order |
| `init-<generation>.dtb` | Staged manifest for the first publication |

Clients keep the last committed rows, manifest, ETag and a local account identifier in `webdav.state`. Native platform storage protects the connection settings separately. The cache includes the complete readable board and must be treated as private.

### Block format

Each UTF-8 JSON object has integer `v` equal to `1`. Only nonempty operation arrays need to be emitted. An ID may occur once per block. A board must retain a workspace. Task parents must exist and be workspaces. Ranks are integers between −9,000,000,000,000,000 and +9,000,000,000,000,000. Sorting by rank, then ID, gives a stable order for workspaces, live tasks and trash. Display sections are derived separately.

| Field | Entry | Effect |
| --- | --- | --- |
| `put` | `[id, parent, rank, flags, text]` | Add or replace a row. A parent of `"-"` denotes a workspace and requires flags 0 |
| `edit` | `[id, flags, rank?, parent?]` | Change state or position without resending text |
| `splice` | `[id, flags, start, cut, insertedText, rank?, parent?]` | Replace a contiguous range in the old text using UTF-8 byte offsets at complete character boundaries |
| `remove` | `id` | Permanently remove a row |

Flags use bit values 1 for done, 2 for unplanned, 4 for pinned and 8 for trash. Newlines on the wire are LF. The current encoders use a splice for a new text of at least 128 bytes with at least 80 unchanged prefix and suffix bytes combined. The maximum block size is 32 MiB, the maximum index size is 2 KiB and the maximum board size is 100,000 rows. These are validation limits, not recommended list sizes.

### Read, merge and commit

1. GET the index with `If-None-Match` when a validator is cached. A 304 reuses the local baseline. A 200 for the same generation must extend or equal the cached prefix. Fetch only the missing blocks. A different generation requires loading its snapshot and patches. A missing block can indicate a concurrent compaction, so retry from the index. A missing index with an existing baseline stops sync.
2. Merge the baseline, the local snapshot and the current remote rows. Independent flag bits, text and position can merge. Preserve conflicting task text as a separate row. Permanent deletions win. Remove orphans, disambiguate duplicate workspace names and retain at most 20 trash entries per workspace. If the result matches the server, no write is required.
3. Upload an immutable new block. On first publication stage a new manifest under a unique name and MOVE it to `head.dtb` with overwrite disabled. Otherwise conditionally PUT the new manifest with the ETag from the read. Conflicts (409 or 412) discard the unpublished data where possible and restart from a fresh index, up to four attempts in total. After 31 patches the next write starts a new generation. Cleanup of the old generation follows successful publication. Interrupted uploads can leave unreferenced files.
4. Rebase edits made during I/O on top of the committed result. Commit the local board before advancing the cache. A server that omits the new ETag on PUT needs one small index read on the next check.

## Verification

The default CTest and Android instrumentation suites run against memory transports. They exercise JSON round trips, edits while linking the first device, conflicting writers, stale history, compaction, Unicode splices, flag-only edits and cached no-op checks. Neither suite requires an account. The desktop test binary also has an explicit `SyncTests.exe --sync <isolated-test-directory>` mode. It uses the credentials already saved in that directory and can change both the test directory and the remote collection. Use only synthetic data and a dedicated test collection for this mode.

The desktop fixture with 150 initial tasks and an additional pinned duplicate produces 16,959 upload bytes on creation, 126 for the first checkbox change (55 for the patch and 71 for the index), and a single conditional request with no payload on an unchanged cached read. Results vary with the text, index length and server. Byte counts exclude HTTP headers, transport security and other network overhead.
