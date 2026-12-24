# MBAACC Steam 三语言架构与实施规格

2026-12-20 · x86 Steam · 设计与离线取证 · 代码尚未实施

目标目录为 `F:\MBAACC\MBAACC_CN`，宿主为 `G:\SteamLibrary\steamapps\common\MELTY BLOOD Actress Again Current Code\MBAA.exe`。以下用 R 表示项目根，G 表示游戏目录，D 表示 G 下的 MBAACC_CN。审计仅作静态反汇编、源代码与本地资源比对、原图解码、音频抽样相关分析。没有启动游戏、构建或部署，也没有触发存档。本文的“实测”限于上述离线范围。跨区域系统的显示、未命中路径、线程时序及设备丢失必须通过第 10 节后才能签收。

## 1. 结论与产品约定

1. 采用原版九包常驻索引、逐条目明文覆盖。原版每次打开条目会重新打开包文件，将流、条目与游标写回包对象。旧版在 CreateFile 层整体替换四个包，只适合启动时固定语言。新版删除整包重定向，不改宿主索引或已打开的流。
2. 语言状态为 `Jpn=0, Eng=1, Zh=2`。宿主只看 `nativeSlot = int(lang == Eng)`。选项值 2 只能存在于菜单值对象、DLL 状态和独立 INI 键。日中转换时 slot 不变也必须更新全部相关资源。每次切换以 DLL generation 作为失效条件。
3. 保留原版语言选项的英文标题和前两项，第三项始终显示独立字图“简体中文”。三个选项在任何语言均可识别。其余 JP/EN 原版固定菜单文字按原值，新增菜单各有本地化。若要求日文模式连原版英文 UI 也全译，需单独建立日文显示目录并评审，不能把原始 ASCII 标签标为缺日文。
4. 在 Options 横向改变选择后立即在本页生效，最迟下一次正常绘制可见。返回时依原生确认语义持久化，禁止因语言重启或重建设备。V-Sync 的原版重启询问属于另一条分支，保留其行为。没有从对局、视频中途切换的入口。
5. 七个交付单元为 AACC 基础、无印／Re-ACT VN、Re-ACT Arcade、MBAC Ver.B Arcade、AA Boss Rush、Drama／Radio、Heroine12。VS 胜利台词单列为跨作品输出，附属于基础模式。公共数据有明确模式作用域，语言隔离与模式隔离分别检查。
6. 当前 revision `8eed505cef594c3d1c01`。本地与安装的 DLL SHA-256 前缀均为 `b39db64b272ebabfd5`，抽查安装端的完整 Boss 目录、402 个 loose、Drama 信息文件与两组追加招式卡，与项目相应文件逐字节一致。独立记录 11 个原版文件全长和哈希，见附录 C。

## 2. 仓库与安装结构

### 2.1 仓库最终形态

```text
R/
  README.md   build.cmd
  source/
    runtime/             hook.cpp、代理导出、各播放器和下列运行时模块
      i18n/              language、catalog、overlay、options、text、resources
      vn/                从 vn_ingame/runtime 迁入，保持可独立编译
    patch/               FilePac、字形、转换器、清单和 runtime_patch.inc 生成
    content/
      common/<mode>/     可复建的非文本资产、路由、控制流、时间轴、稳定 ID
      jpn/<mode>/        日文文稿、姓名、专用 UI 和参考键
      eng/<mode>/        英文文稿、专用 UI、原版覆盖修正
      zh/<mode>/         简中文稿、专用 UI、字形映射来源、校订
    fonts/               建库字体与授权证明，按实际用途决定分发
    third_party/         JSON、stb_vorbis 等及原授权
  tools/
    builders/            各模式生成器及 vn/，共用 source/patch，不反向导入 tools
    checks/              离线、原生、Unicorn、资源覆盖、ZIP 和迁移对账
    authoring/ research/ 翻译工具、原版研究与离线探针
    package_release.py   玩家说明.txt
  .build/
    inputs.local.json    仅本机路径、来源与哈希，原始提取物保留原位
    generated/<rev>/     生成头、对账、校验、反汇编清单及 coverage.json
    stage/<rev>/         只含可发布树，构建成功后原子发布
    tests/               截图、对照、独立缓存和假存档
  release/               ZIP 与构建收据
```

模式目录只允许 `base, vn, react, mbac, boss_rush, drama, heroine12, vs`，其中 vs 只承载派生物。`common` 表示语言无关，仍按模式区分。`common/base` 不是各模式任意回退目录。跨模式共享须在清单写明消费者。将现有 R/Saves 原位保留到备份并验证迁移完成，禁止把存档当源码清理。旧 bin、packs、extra、vn_ingame/packages 和 coverage.json 在迁移期只读参照，不作为 v2 发布来源。原盘、下载、Steam 和现有 .build 下的提取物不随目录整理移动。旧构建入口在切换前提供转发兼容，并同步修正 MSVC include、检查程序和 README。

### 2.2 玩家树和版本边界

```text
G/
  dinput8.dll
  MBAACC_CN/
    active.json                       schema、rev、manifest SHA-256、DLL ABI
    releases/<rev>/
      manifest.json                   所有合法输出，stock 引用、作用域、哈希
      common/<mode>/...               音频、视频、背景、角色、路由、无字素材
      jpn/<mode>/...                  只含本语言增量和该语言目录索引
      eng/<mode>/...
      zh/<mode>/...
    licenses/   玩家说明.txt
    Saves/    logs/                   玩家所有，ZIP 不携带、不覆盖
  System/_App.ini                     游戏现有文件，只增加 [System] Language
```

示例为 `common/boss_rush/routes/shiki_boss_table.txt`、`eng/boss_rush/scripts/shiki_boss_rash08.txt`、`zh/base/fonts/fontl.fnt`、`jpn/boss_rush/grp/nextstage_aa/c_name/map_cn16.dds`、`common/drama/radio/01.mp4`、`eng/drama/chapters/radio/01.json`、`zh/heroine12/chapters/01.json`。宿主虚拟路径中的 jpn、eng、jp、en、_eng 由路由表解释，物理目录不在 zh 下再套 jpn。hash 按规范化清单、输入哈希、工具与 ABI 版本生成，不含自身、绝对路径、时间戳或 ZIP 时间。DLL 内嵌 schema 与资源接口哈希，active 指向完整不可变的 release。语言切换只在同一 release 内发生。

**初次迁移。** 先建旧文件逐项账本 `oldPath,sha256,mode,consumer,language,encoding,logicalId,decision,newPath,why`。按内容与实际路由分类，所有重复和丢弃项也须有去向。`packs/<rev>/loose/story/battle` 在运行时优先于 extra，逐字节比对发现 MBAC 37/154、Re-ACT 36/150、VS 12/42、Boss 9/56 存在差异。保留原件和生效版本的哈希，将可编辑源重新编译，按原字形映射复核内容、命令、换行和语音后只发布一份。两张 Boss 表在 extra，不在 loose。旧输入不得被覆盖或二次转码。

### 2.3 编译和解析协议

```text
AssetKey = (mode, logicalPath, variant, role)
Record   = {id,scope,lang,sourceKind,sourceRef,path,bytes,sha256,encoding,
            fontSetId,container,originalEntry,allowedModes,required,reason}
Catalog  = {schema,abi,rev,stockHashes,files,hostAliases,locales,coverage}
Snapshot = {lang,nativeSlot,epoch,catalog,fonts,menuAtlas,text,sceneResources}
```

- authoring 统一 UTF-8，控制流模板文本槽用稳定 ID。剧情推荐 `作品/脚本/命令种类/序号` 加原文哈希、说话者、语音和控制序列校验。胜利表另外使用对手、条件、表情、cue、重复序号。源文或控制流变化将已有译文置为需审校。每个 ID 的三语状态只有 stock-ref、approved、intentional-empty、not-used 或明确缺失，后者阻止正式发布。
- `encoding` 区分 ascii-control、cp932、cp936-ui、bitmap-stock、bitmap-zh:<fontSetId>、utf8、binary。纯图片要标记 text-bearing、neutral 或 intentional-blank 与核验依据。带字视频、片头、结尾滚动字幕、地图、姓名牌、调色盘内文字和 DAT 内文字逐项检查。相同哈希不证明语言无关。可将无字底图放 common 并每语叠字。共用英文美术须有明确三语批准记录。
- `resolve(snapshot,session,path,operation) -> Stock | Override(fileId) | Absent | Error`。先确定模式和语义再选择当前语言，随后仅允许该模式授权的 common 及显式原版引用。JP、EN 可直接读取对应原版路径。ZH 可显式复用经验证无字原件。必需文本、姓名、字形和语言图片缺失时拒绝目标语言事务，绝不静默借另一语言。可选资源缺失按 manifest 明确隐藏。mod 虚拟路径不得落入旧 extra 或宿主当前目录。
- 路径规范化使用相对 G 的受限 ASCII 资源名，折叠斜杠、前导 .\ 和 ASCII 大小写，按组件比较。拒绝越界、UNC、ADS、重解析点逸出、归一化冲突和超长原生缓冲区。非资源、用户输入、Steam、系统目录、存档和写操作透传。复制到固定长度的原生路径只放短虚拟名，物理路径用宽字符。原版非 ASCII 资源名按来源 CP932 解码，不能拿中文字库编码解析路径。
- 路由键包含场景、edition、inArcade、VN 战斗、人物、side、style 等实际依赖。探测与打开共用同一纯函数。旧 `resolveExtraAssetPath` 同时处理共享 BGM 循环，迁移时将循环设置移到确认打开或原版音轨真正选中之后，避免文件存在性探测改变播放。保留 `setStoryEdition` 切换时清 RVA 3B63D0 的 DAT 路径缓存，语言相关 DAT 再按 epoch 失效。
- `tools/package_release.py` 去掉遍历 extra 的扩展名白名单、扫描 loose、依赖 DLL 内旧目录字符串和对照作者树复制。两个输入模式 `--staged` 与已安装检查均只依据 active、ABI 和 manifest。核对 11 个原版哈希、每个输出的字节与哈希、所有声明依赖、三语键集合、剧情字号库一致性、播放器清单和授权。拒绝未列出的发布树文件、路径冲突、旧根混入、调试材料和存档。ZIP 严格按清单排序，保留 JSON、stb 和实际分发字体授权，写临时包再 testzip、独立解压重算哈希并经同一个 resolver 回放。最后同卷原子更名。运行中只进行 staging。后续获准安装时先备份 DLL 与旧清单，游戏自然退出后安装新树和配套 DLL，最后切换 active，失败恢复旧组合，保留旧目录供回退，不自动删除。

## 3. 原版内存模型与可热切换的文件路径

### 3.1 地址与安装规则

PE32 i386，ImageBase 00400000，时间戳 586E1804，DllCharacteristics 8140，有 .reloc。`B = (uint8_t*)GetModuleHandleW(nullptr)`。正文默认六位数为十六进制 RVA，方括号注明 VA 时为反汇编首选地址。譬如 `settings = *(void**)(B+1BB170)`，与 `[VA 5BB170]` 等价。结构偏移也为十六进制。绝对操作数 oldVA 按 `B + (oldVA - 400000h)` 比较。实际加载地址与原始文件偏移不可混用。按 PE 节转换文件位置，避免目前生成器中对 .text 的固定差值扩展到其他节。

安装先检查 EXE 哈希、架构、节范围、每个指令/立即数、分支目标、IAT 归属和 vtable。附录 A 有指令边界，附录 B 有全部 200 个重定位操作数。现有 `kSections` 不包含所有新页，按实际 patch span 生成并跨页保护。构建单一有序 patch list，阻止重叠，记录原值。安装只能在安全初始化点一次完成，任一失败反向恢复，恢复页面原保护、FlushInstructionCache。切语言不重写正在执行的代码。代理加载时只做必要转接，不在 loader lock 下解包、创建 GDI/D3D 对象或等待线程。所有包装按 x86 MSVC 编译。E8 工厂检查 rel32 目标，FF 15 调用与 IAT 槽区分。naked 中段保留活动寄存器、栈、标志及使用中的 XMM/x87 状态，跨 ABI 不泄漏异常，jmp trampoline 必须重放完整指令并按新地址修正相对分支。

### 3.2 Pack 和文件流

- `1194EB → 0753B0` 在读取游戏设置之前注册全部包，`ECX=B+3D5EA4` 即 VA 7D5EA4 的 vector 本体。+0/+4/+8 为 begin/end/cap。`11F300` 为 thiscall(path,alias)，ret 8，返回 0 或 1。每包分配 80h 字节对象，`11F750` 构造，`11FCC0` 加载，成功以 1Ch 节点保存 +0 包指针、+4 别名 string，`01F960` 追加。失败不插入。不能硬编码失败后的序号。
- 注册次序如下，左到右即查找优先级。

|序号|0|1|2|3|4|5|6|7|8|
|---|---|---|---|---|---|---|---|---|---|
|包|0008|0003|0005|0002|0007|0000|0004|0006|0001|
|调用|0753C0|0753D4|0753E8|0753FC|075410|075424|075438|07544C|075460|
|实读条目|378|2426|6721|1530|848|69|28|9|74|

- 实现按 `mgr= B+3D5EA4, vec=readPtr(mgr), node=readPtr(vec+4*i), pack=readPtr(node)` 逐级验证。pack +0 vptr，+4 可用标志，+08 路径 string（+18 长、+1C 容量，容量 ≥10h 时取外部指针），+20 是 34h 字节头，+38 为数据段起始，+40/+44 为目录/文件计数，+54/+60 是两个向量，+6C 当前条目、+70 相对读位置、+74/+78 内部查找状态、+7C 当前底层流。11FD66 读头，11FD9A 读余下索引，11FDA1 即关闭构表流。目录和文件向量在 11FDC3/11FDD0 预留。条目 +1C 为查找关联字段，+20 相对偏移，+24 长度。索引驻留，文件 HANDLE 并非常驻的九个平行槽。
- `11F410` thiscall(manager,path)，ret 4，先到先得。11F449 调 11FBD0，通过 PathFindFileNameA、PathRemoveFileSpecA、1202A0、120470 解析。命中时分配 5Ch 流、06B170 初始化，11F488 以包本身的路径调用 06B260，11F4A7 写 pack+7C，11F4D5 写 +6C，11F4DE 定位到 `pack.body + entry.offset`，+70 清零。返回 EAX 是同一个 pack 对象，失败为零。11F5E0 同 ABI，查目录并查文件，最终返回 0/1，只处理存在性。
- `06B260` thiscall(stream,path,bypass)，ret 8。bypass=0 先调用 11F410，命中时 stream+0 为零、+1C=3、+58 指向 pack。未命中走 06B2AD CreateFileA，成功后 +0 为 Win32 HANDLE、+1C=0。包文件再次进入 06B260 的请求也会查 manager，务必让 `./000?.p` 顶层请求无条件走原包，不匹配条目覆盖。0769C0 等有内联的同类逻辑，单钩 06B260 会遗漏。
- `06B2F0` 查询长度并缓存至 +28，packed 分支由 +58 → +6C → +24 取。`06B350` thiscall(offset,origin) ret 8，packed 转 11FB50。`06B3C0` thiscall(buffer,capacity,count) ret 0Ch，+30 数据缓冲，+20 已读，+24 请求，+48 控制数据所有权。06B4AC 转 11FA70 thiscall(dst,size) ret 8，读 +7C、处理包数据、累加 +70。06B5A0 关闭流，06B606..644 从 +58 找 pack，关闭并释放 +7C，清 +6C/+70 和关联。卸载时 075297 调 11F500 销毁节点，120610 释放全局向量存储。不能在切换时调用任一整表清理函数。
- 因而同一 pack 上两个重叠打开可覆盖其单一读状态。仅把 CreateFile 重定向到另一版会混用缓存偏移和新长度。两个独立 manager 虽可各自解析，仍有复用和重入、注册顺序及关流风险。本方案只留下原生 manager，改动条目各自取得独立真实文件 HANDLE。不要实现伪 HANDLE 或拦截系统 ReadFile。

### 3.3 原包优先级和逐条目覆盖

四个旧 shadow 与原包的键集合分别完全相同。使用项目 FilePac 逐项比较解包后的内容，发现 835 项变化。下表为新 manifest 的初始覆盖集合，须再加入此前 loose、额外模式和新译修正。

|包|变动数|分类|
|---|---:|---|
|0003.p|371|command 127，vsdemo_aa 95，nextstage_aa 88，bgselect 53，c_sel_aa 4，FontEx00、option、system、training 各 1|
|0004.p|14|jpn Information 10，font、fontl、fonts 各 1，GameText 1|
|0007.p|264|jpn battle 224，jpn st_name 40|
|0008.p|186|jpn APM 186，两个 default 与原包相同|

构建端对这些条目保存可追溯的逻辑映射和旧明文 SHA。新接口可直接产出明文；无须生成四个整包后再解出。JP/EN 从原包或本语言修正取得。ZH 的 GameText 改用第 5 节行级选择。保留旧包作为构建对照，不允许把含原版 JP/EN 无关文件的整包放入 zh。按九包注册顺序做重名分析，记录最终胜出的 stock pack/entry。

1. `packOpenHook@11F410` 保留现有六字节 prologue 和 ECX。命中 Override 时直接 `xor eax,eax / ret 4`，让宿主走普通散文件。Stock 走原 trampoline。`packFindTexHook@11F5E0` 对已验证且可读的 Override 返回 1；随后真正打开仍由 11F410 返回 0。当前两个钩子均返回 0 的做法对部分探测不稳。Absent 必须同时屏蔽打开、属性和存在探测，禁止回落到过期文件。命中检查限定全局 manager。
2. `GetFileAttributesA` IAT 16B124 与 `CreateFileA/W` IAT 16B07C/16B1EC 接受相同快照，物理路径调原始 W API，保留共享、打开标志、异步和错误码，透传非资源。16B1EC 在主 EXE 的静态引用为 142DC0、1435F8；主游戏资源读取以 A 路径为主。移除 `archiveFor/openArchive` 四整包替换、旧启动大小检查和裸 extra 通配回退。使用线程局部重入保护。只覆盖已知资源只读打开，不承接创建、删除、写入或带删除权限的请求。失败时回报确切 fileId 和 epoch，禁止偷换成旧字库下的文本。
3. 纹理 `119D30` 是 ECX=无后缀路径、栈上两参数、调用方清 8、EAX=宿主纹理包装。`119DB0` 为 ECX=路径，EDX=输出文件对象地址，栈上两参数，调用方清栈。尝试 .dds、.png、.bmp。119EB2 查 pack，119EC2 查属性，119EE3 执行 06B260，119F54 读入。119D74 转 10E7E0，释放临时文件和缓冲。保留源后缀，若只提供低优先级格式则为同 stem 的高优先级原文件生成显式屏蔽记录。避免 DDS 遮盖 PNG。不要把无后缀路径直接交给 CreateFile。
4. 从 probe 到 open 使用场景加载作用域持有不可变 snapshot。工作线程任务携带创建时 epoch，激活时要求不存在跨代未完成的本地化加载，无法给任务传上下文的路径必须等待队列空闲。提交期间拒绝新的语言相关任务，先等旧任务结束，再切换。禁止持有全局互斥量去等待可能回调 resolver 的 I/O。已发给宿主的文件句柄交给原关闭路径，绝不因 generation 变化提前关闭。释放旧文件映射必须晚于最后一个读者。stock 音频流可继续播放。
5. `story\battle\jpn` 的 13 个路径操作数目前指向 g_storyBaseDir，而 `eng` 另有 15 个。英文会绕开旧 edition 分派。推荐保留两套原始字符串，resolver 在读取两种前缀时按模式把原请求转为本模式实际文件，保留 `Ex_table`、特殊开场和结局选择。若现有脚本逻辑依赖显式虚拟目录，则两组操作数在启动时同时改为各自常驻短字符串，统一在 resolver 做模式转换。禁止切换时修改全局可变路径缓冲。逐条检查 06E540 系列、073A20、0DA7F0、0DD1D0，最后一条由 0DD299 格式化 `%s%s_win.txt`，0DD2A8 读取。不得用 `isArcadeMode()==false` 一条规则误接管 VN、训练或回放。

## 4. SELECT LANGUAGE 与事务

### 4.1 菜单对象和持久化

|位置|反汇编证据|实现|
|---|---|---|
|119514 → 0F3090 → 0F309D|调用 0F2B20 载入 _App.ini。0F30D5 可能立即调用 0F2DB0 保存，早于 119521 → 028870|复用 loadAppIniHook/saveAppIniHook，原函数均按现有 cdecl 无参调用。另两处 save 为 02977E、0F3168。保存 Borderless 后写同一绝对路径、同节的 Language。早期载入未结束时不写默认值覆盖合法选择|
|028870..0289CB|从 System/_AAGameData.dat 读 1ECh 字节，028982 释放临时数据，02898A 验证。02835D..36A 对 17C 作有符号 0..1 检查，非法进入重设；028730 最后跳 028570，028602 缺省值 1|把 selectJapaneseResources 改为 selectNativeSlot。0289A8 覆盖 10 字节，test edi,edi，为空跳 0289C5，否则只写 0/1，恢复 mov eax,[edi+1E8]，回 0289B2。不要把 2 放入游戏二进制设置。默认/损坏数据被原函数修复后再套映射|
|088384..0883CE|035100(this,display,key,flags) 生成行，key 是 RVA 186D7C SELECT_LANGUAGE。vptr 指向 1835B4，+50 当前索引、+54 宽 140h、+58/+5C/+60 值向量|沿用原行和宽度，保留原始 key 和查找语义|
|0883D2..08844D|两次分配 34h，034DB0(this,display,key,value) ret 0Ch，前两个 string 位于 +0、+18，值 +30。原 key 之一拼为 JAPANSE。显示操作数 0883F6、088433，原值 0 和 1|原 key 包括拼写不改。去掉将首项中文化成“简体中文”的映射。标题显示操作数 08838C。固定显示 JAPANESE、ENGLISH、简体中文|
|08845F → 01F960|调用前 ECX=向量，栈顶为 item**，ESI 为语言行|仿现有 Borderless 的 0887E8 包装。用 `__fastcall(vec,unused,item**)`，宿主 `12CD13` cdecl 分配 34h，调用 034DB0，参数为独立显示 token、`SIMPLIFIED_CHINESE`、2。thiscall vtable+44 即 034FA0 附加，最后调用原 01F960 一次。验证指针、vptr 和原数量=2，不重复添加。由原行接管值对象，不用 DLL CRT delete|
|034F10、034F90、034FC0、034FD0、034EF0|vtable+1C 方向 6/4 按数量夹紧、+2C 返回数量、+24 设索引、+28 取索引、+18 根据索引返回值|不需要手改上限。最后一项再向右保持原生夹紧。取值前校验长度和索引|
|088E40、088F50、088F5D|088A9D 初始化、089CB6 默认重填。04C9B0，thiscall(page,key,value) ret 8，按值遍历|替换 088F5D 的 E8，`__fastcall(page,unused,key,int)` 用事务选择值调用原函数。预先记录 page 指针供失败恢复，不把 slot 当作三态|
|089A2C..089A51|每次更新查询 04C890、+28、+18，写 `[ESI+17C]`。089A4C 已为下一个调用压栈|在 089A51 替换 6 字节，记录 EAX 到 requested，宿主写当前已生效 slot，保留 ECX、栈顶下一 key 和活动状态，续 089A57。无有效语言行时维持原值|
|089282..0892A3|退出同步有第二处 `[EDI+17C]=EAX`，前面 08929C 已 push Vsync。089080 由 08A0D1、08A0F0 调用|同样替换 6 字节，续 0892A9。保留 EBX、ECX 和已有参数。读有效菜单值，保证后续 028790 只看到 0/1。两个写点不能漏任一处|
|089CA5、089CB6|Default 调用 028730 后再次填表|包装 089CA5，原生重置其他设置后把原版默认英文记为 requested，重投影当前 slot，088F5D 用 pending=Eng。若产品要保留用户语言，只改此策略|

新键定义为 `[System] Language=0|1|2`，复用现有 W 版 Profile 路径，去首尾空白后严格解析一位十进制。首次迁移缺键默认简中以保留旧 MOD 体验，这是设计选择。无效键记录告警并用默认，目标资源无效则回退最后完整快照或启动前关闭该版本 MOD。程序早期写 ini、分辨率、Alt+Enter、无边框模式不应重置所选语言。保存只写 committed，不重建整个 INI，不动 _AAGameData.dat 布局。写失败时保持当前画面、记录未保存状态并重试，UI 明示。若磁盘读入的 stock 数据本身非法，原生校验前不能让其他读取者访问该块，载入完成后断言 slot 合法。

### 4.2 切换时序

`08B430 → 08A150` 是 Options 帧分派。`08A195 → 089E10` 初始化，`08A206 → 089FE0` 处理输入。08A01F 调 [page.vptr+8]，08A056 检查 [page+78]==4，08A060 检查 +94，08A0D1/F0 写回，08A0D6/F5/FA 有保存。08A20B 重新取 VA 81E970，08A213 [vptr+14] 绘制，08A216 使用背景，08A264 销毁。推荐包装 08A206 这个无参、普通 ret 的 call，先执行原 update，返回后再执行语言事务，避免在值对象迭代中重建 UI。当前页绘制若资源尚未准备好，显示旧快照，维持焦点，并挡住重复确认直至完成或明确回滚。禁止在 Present 内重新跑整套初始化。

```text
onEnter     saved = committed, requested = active.lang, remember page + epoch
onChange    requested = checkedMenuValue, keep old slot until swap
prepare     target = validated snapshot(requested), resolve all required assets
            validate INI, preload fonts/atlas, prepare Options info off to the side
afterUpdate if requested != active.lang and safe and page alive:
              acquire publication barrier, recheck page / target / deviceEpoch
              exchange resource pointers and derived state, set host slot
              publish target once, enqueue old objects for deferred retirement
              release barrier, render entirely from target
onExit      if native path saves settings: commit last successful target
            if a real cancel/discard path is observed: restore entry snapshot
onFailure   keep previous view, restore menu selection via 04C9B0, show reason
```

- 仅允许 Options 正常交互且非按键捕捉、子菜单和屏幕确认框，无活跃战斗、网络连接、剧情、对话、媒体解码、加载任务和设备重置。使用现有游戏线程及资源创建线程标识。`[page+C0/C4]`、+78、+B8、+C8 与全局 screen/transition 标志结合判断。预先在进入 Options 时准备三套小资源，连续输入合并到最后请求。不可在切换时重新分配全部游戏对象。只读快照由读者持有至调用结束，主线程将 slot 与资源指针作为一次事务更新，单靠 atomic<Lang> 不足以同步宿主指针。
- 特别处理同帧切换并退出。08A206 返回前原函数可能已调用 028790。包装 Options 内 08A0D6、08A0F5、08A0FA 保存点，若有不同的 pending 则在安全点处理后再让原生保存看到最终 slot。优先在 `08A01F` 返回后、`08A022` 开始退出检查前插入一次事务，使用 08A022 的完整六字节 `mov ecx,[VA 81E974]` 为接续点，执行后回 08A028，保留 EAX、已有栈和标志。08A206 包装用作帧末补偿与退场检查。异步准备未完成时禁止本帧确认离开，或拒绝此次变化并恢复旧值。不得先写 2 再钳制。`0892A3` 退出路径只接受已准备值，遇到不一致恢复最后成功值。08A0D1 的 ChangeScreen 中间保存与最终离开区分。原版普通返回会写设置，不凭按键名称推定取消。
- 失败回滚顺序为旧 slot、旧字体/衍生表、旧菜单图集、旧页面帮助与上下文、旧原始字符串选择，最后恢复索引；未提交资源用各自原始分配器释放。没有事务时应保持原始时序。挂接现有 Reset/Present 逻辑（10F47E、10F2E4），重置期间只排队请求。Present 提交后才可退休旧绘制对象，仍有 GPU 引用时用合适的 D3D9 查询栅栏或原有资源生命周期，不用固定帧数猜测。必要时保留两套小字库直至退出。

## 5. 缓存目录与重建方式

### 5.1 位图字库、字图、APM

|对象|存储 RVA|来源和生命周期|
|---|---|---|
|fontl、fonts、font、fontl_eng|1CA9A0、1CA9A4、1CA9A8、1CA9AC|074F2A/39/48/57 调 0769C0，074F34/43/52/5F 写入。ECX=路径，EAX=缓冲，普通 ret，额外 push ecx 为调用点栈平衡，非 ret 4。076A5E 增 +48 并取 +30，临时流关闭后数据交调用方|
|第二份 font.fnt|1BB5E8，标志 1BB5E1，相关结果 1BB5E4|03CF29 守卫、03CF3F 加载，03CF69 用 fontl/fonts 生成纹理；03CF90 调 10E590、03CFA9 调 12CF2D，03CF83 清标志。未发现 03CF10 直接 E8 或绝对入口引用。只在标志实际置位时等待相应 UI 退出，禁止把这份地址并入主数组|
|FontEx00_eng、FontEx00|1BF854、1C4490|074F6D/80 载入，074F7B/88 保存，0DCD63/A5 和 1151A6/D8 为引用操作数；0750D8..075108 以 10E590 释放。当前 DLL 的 drawLocalizedLabel 也硬取 1C4490|
|apm_com_default_1p/2p|1BEFE8、1BEFEC|074F9D 按 slot 选择前缀，074FCA/D7 写。08AC8C/92 消费，075100..138 释放；四个 default 在旧版中文包没有变化|
|对战专用 APM|1BC368、1BC36C|074FDC/E6 清零，08B3E9 → 08B940，08B9BE 按语言选择格式，08BA06 打开。08BB30 经淡出条件释放 08BB82/9B。不得覆盖为默认卡，变更时让现有播放完成并在下次请求重建|

**实施。** 首次加载始终保留原始四份字体。对 074F24..5C 的原版读请求设显式 stock scope，在 074FDC 之后或第一次安全的菜单准备点，用 scoped target 加载三份 zh 字体，验证 fontSetId，再按当前语言绑定。不要让 ZH 初次启动把原始银行标记错。两套分别是 `stock[4]`、`zh[3]+borrow(stock[3])`。FontEx00 原版两份保留，zh 的原图有改过的姓名牌，另载一份。菜单文字图集独立于 FontEx，不依赖原图空白。APM 允许按相同 SHA 共用，跨语言文字必须使用单独资源。

每次更新字体后重算 `113690`。ECX=索引，普通 ret。074F8D/8F 的开机调用固定传 0；1140FC..118 在剧情状态中传英文 3 或其他 0。按当前状态选择，Options 采用开机参数，后续剧情照原逻辑。函数根据头的 +2、+4 更新 RVA 1B5090、94、98、A4，英文还将 fontl_eng 头复制到 3CE49C 并将 +8 和 +8+FDFE 写到 3CE4A4/A8。JP 启动后首次切 EN 必须填好这些指针，切回不能让被释放的字库仍被引用。检查 06FEF1、0A68A4、0DCD0F、113B13、114E9E、11514A、1151FA、11538B、116F66、11703C、117166 的英文宽度、纹理与排版分支。

退出前在 0750D8 前解绑额外持有的纹理并只让原生释放当前槽一次；备用纹理用 `10E590(ECX=wrapper)`，它从 VA 7EA594 管理器注销并释放内部对象，不等于直接 Release。位图缓冲使用与 075279 同一 `12CF2D` cdecl 释放。07526D..290 循环从 VA 5CA9A0 到不含 5CA9B4，实际扫五格，第五格 1CA9B0 保持原样。最简单的所有权策略是正常退出前恢复原始四槽和原始纹理指针，释放 DLL 另取的每个唯一资源一次，宿主负责原件。若设备重建替换了 wrapper，必须更新登记而非继续复用失效引用。

### 5.2 GameText

0754E5 是 0289D0 的直接调用。028A30 先执行 028DD0 释放原行，028A3C 读取 GameText.ini。028A49 查 Japanese，028A8E 创建两份 18h 字符串，028AE3 追加行。028B18 查 English，028B91/BB4 按顺序写 `begin+i*30h+18h`，无按键关联。VA 7D5CEC/CF0/CF4 为向量。原版和旧 shadow 的两个区各 134 个键且顺序相同，英文区字节相同。028C70 由 ECX 传构造目标、EDX 传行索引，返回 EAX=目标，普通 ret。公式为 `begin + row*0x30 + slot*0x18`，无边界判断。slot=2 将读下一行首列，最后一行越界。

始终从 stock 读两列。编译 zh 时与两列按顺序严格校验键、格式占位符、反斜线指令、编码与 200h 读入缓冲上限，生成 134 项带长度的 CP936 显示数组。推荐在 028C70 入口用 `__fastcall(out,row)` 验证 row，合法 JP/EN 跳原跳板；ZH 初始化原生 SSO 空串（+14=0Fh，+10=0，首字节 0），调用 `003F50` thiscall(out,bytes,length) ret 8，返回 out。非法索引输出安全空串并报告调用点。可选钩 028CB1 → 003E20 复制点时必须匹配 ret 0Ch，不能把 char* 当 18h string。两种方式择一。不要在切换中调用整表析构。附录 A 收录 103 个直接调用候选。返回的是拷贝，已持有者由场景重建，增加调试追踪记录行号、epoch 与缓存所有者。若路径通过 bitmap 或特殊网络编码，按消费者的编码契约另编，禁止全局猜测。

### 5.3 Information、帮助纹理和网络

唯一直达 `11E740` 的八条调用链如下。它是 thiscall(info,path) ret 4。11E7B2..7E1 清 +B0..+B4 的行向量，11E7E8 打开，11E926 查 Information，11E95F 以 200h 读取，11EA05 插入。下列对象随相应页面创建、释放。文件不随每次 draw 自动刷新。

|文件|页面构造或初始化 → 加载点|析构中调用 11E240|
|---|---|---|
|KeySettingInfo.ini|038130 → 038340，来源 0897F7、0A4119、0D806A|0383D9|
|SteamNetworkInfo.ini|03AAE0 → 03AB88，03F500 → 03F592|03A76E、03F4E2|
|GameMenuInfo.ini|084140 → 084990，08571F 创建|084AFE|
|OptionInfo.ini|086C60 → 088C94，089EF5 创建|088D33|
|PauseInfo.ini|0A32F0 → 0A3B04|0A3C68|
|Training.ini|0D6320 → 0D7806|0D7903|
|VSResultInfo.ini|0DB770 → 0DBB5F，0DBB55 另有无语言子目录的 VSResultInfoNet.ini|0DBC38|

Options 当前页 VA 81E970，大小 E0h，+D8 指向 104h 帮助对象。`11E580` 将输入 key 与 +BC 比较，相等时直接返回 +D4 的缓存值。`11EAA0` 按 +50 选择直接文本 +54/+6C 或 key +20/+38，+84/+88 持有两套绘制对象。11DE00 自身又比较文本并缓存纹理。只重读文件会留下同名 key 旧图。0893B3 更新在 08946C、0894A1 写 key 之前，存在一帧顺序问题。

建议构造新 info：`12CD13(104h) → 11DFF0(this)`，参照 088C02..59 设置 +EC=page+A4 的值，+F0=1B8h，+F4=48h，+F8=0.7f，+FC=0.9f。用目标语言路径和 target scope 调 11E740。校验必需 key，按当前稳定 key 经 003F50 复制 +20/+38（按 SSO 取实际字节和长度），在无直接提示或对话框时才换入 +D8，调用一次 11EAA0 生成目标纹理或等下一正常 tick。11E740 没有可靠的布尔返回约定，通过行向量、必需记录和试绘确认。旧对象在安全点调用 11E240 后 12C38E，仿 088D33/39。11E490 会清表及释放 +84/+88，不能当清缓存的轻量函数。主菜单若仍驻留同样按其构造参数重建，否则自然重新进入。不要在 update 栈内销毁整个页。

网络文字另有路径。11DBC0、11DC40 按 slot 复制 NetVSSelectWord.ini 与 NetVSKillInfoWord.ini 的完整路径到栈上参数，ret 4，vtable 槽 18BF80、18BF74。静态对象 RVA 1B5A64、1B672C，+4 为延迟加载的表。07A0D0 检查 +4，07A146 调虚表取名，07A153 交 079CD0。08246D/72 及 0948xx 路径会释放前者并清零。无活动网络读者才仿原版用 ECX=表且再 push 表调用 07A070（ret 4）并清对应 +4，让首次查询重建。后者本构建未见同等游戏期直引，必须以实际非空及所有权为条件。原 0004 含每语 10 个 INI。NetVSSelect.ini 没有直接同名静态字符串，VSResultInfoNet.ini 也不在 0004 的这 20 项里，不把二者混为一份，加入访问追踪，禁止伪造命中。

### 5.4 场景纹理、文字与宿主硬编码

|类别|装载、缓存与切换策略|
|---|---|
|Options|089E5F 拼 `.\grp\option\` + `%sopt_BG`，089ED1 → 119D30，VA 81E984，089FC3 → 10E590。当前改的是 loading00.png，背景 opt_bg.dds 没变。背景可留，整页 089F70 只在退出时释放。V-Sync 提示按 089B1F 单独选语言|
|系统与加载图|074F1F → 073D20 读 _sysfont.ini，073F8B/90 拼 DBGFNT%02d，073FB5 打开，属于启动资源。不要误认成 FontEx00。grp/system/loading_00.png、grp/option/loading00.png、c_sel_aa/_mapsel_n00.png 和 grp/training/training.ini 在旧包中改变；EXE 没有前三者完整名称或 training 目录直引。仅有的 Training.ini 独立字符串 188E04 被用于 Information。对这些项保留增量，记录实际请求方和首次读取时间，不能宣称已证明是启动缓存或未使用|
|训练、指令|0D77D0 的帮助窗口与训练面板文件分开。0A4BE0 由 0D1CD5 调用，0A4C7A 选择 com_txt，0A4CC4 选择 sys_com00/02 或 _eng，0A4D37 选择 com_cname；01/03 共用。0A5829、0A589E、0A5C9A、0A68A4 还按语言选择宽度、切片、字库。进入指令页重新实例化。不能只替换 bmp|
|选人、选场|07E7B0 → 07E90F → 07EAB0，07EAD1 调 0E3BF0，两次循环写 VA 7B4360/64 stride 8。07EB00/07、10B584 调 0E6C70 / 0E0900，0E6D8B 与 0E0A78 选 style。07E928 → 0E24E0，0E2697 和 0E2777 依次尝试加载 stsel_en 与 stsel_jp，0E2E30 在显示侧分支。退出链 08247C/81/86 清选人对象。两种路径可能在一场同时被读，禁止简单把 eng 和 jpn 全改同一文件；各图按实际槽解析|
|下一战|0F7CE0 的直接调用点 085A87、08F0CB。0F86FC 拼 bg_name，0F87CC 存 VA 7B4A90 数组；0F8839 按语言选 c_name，0F891C 写 7B48B0，0F8A18 写 7B4900。08F212 → 0F8A50 的清理循环到 0F9264。虽用全局地址，生命周期随过场。07561D 调的 0F7C20 是相邻的另一函数，不能当作加载入口|
|VS、胜利、剧情|1028AA/E3 选择 vs_command 前缀和 99 后备，102BD5 影响布局。116AE6 决定 story/st_name 前缀，0DCD0F、0DCD9B、0DCE73 是结果文字。113730 加载脚本前调用 1137E0。语言切换仅在这些场景结束之后，下一次进入重新建资源，禁止清空仍在播放的背景或战斗状态|
|联网、回放、提示|05EEF1、07E994、085073/96、091486、093205、0978B7 除文字还影响格式和位置。页面复用要用 epoch，不能沿用旧文本纹理。设定初始化的全局对象与场景临时对象分别建账|

为发现动态拼接和间接引用，在开发构建给 `11F410,11F5E0,06B260,0769C0,119DB0,119D30,10E7E0,10E590,11E740,028C70` 加轻量 trace，记录 caller RVA、线程、帧、sceneId、slot、语言、路径、实际 fileId、返回 wrapper、销毁和 epoch。通过加载结束时的文件对象与缓冲关联纹理。对每个语言敏感资源输出 `加载 → 持有者 → 最后一次 draw → 释放/再次加载`。未知持有者阻止发布。对确认跨场景存活者增加逐对象 prepare/commit/retire，或保留不可变的三套小资源，不能直接扫内存替换同值地址。静态无 xref 不证明零访问。

## 6. 文字接口与 Windows 区域无关性

### 6.1 菜单标签和嵌入字符串

实读 `ui_labels.py` 和 `.build/runtime_patch.inc`。`coverage.menu_labels=138` 只统计 LABELS。生成器 make_header 将另外 62 个 GBK_STRINGS 合入 kLabels，实际 200 指针写入。138 个均为 push imm32 的显示地址且原文全 ASCII。另 62 个中 2 个是字体复制循环，60 个为原始字符串。旧 kSettingsValues=73，kBindingActions=12，kTrainingValues=69，图集 286 个字图。附录 B 给出所有操作数及原文。不要只处理前 138 个。

**L 类。** 把按中文去重的 sprite id 改为按语义 ID（构造位置或 action+field）分配稳定 token，三语可独立排版。使用现有 `1F + 三位 ASCII 十进制 + NUL`，生成时断言不超过 1000 和无冲突，扩容如需更长格式必须同步改测量、解析和校验。只在启动时把 L 类显示操作数改为稳定 token，保留原查找 key、按键、保存值和分支条件。`0883F6` 与 `088433` 作为特殊语言项固定含义。JP/EN stock 显示由 token 指向原字面值，直接交给原 draw/measure trampoline，或使用经对照一致的原字图。新增模式和第三项使用各语言独立的字图与尺寸表。确保原生未识别 token 的渲染路径有专用桥，特别是对话框、子菜单和快捷键说明，调试版发现控制字节露出即失败。

`0740F0` ECX=x、EDX=y，调用方负责清 10 个栈参数，args[0] 为文字、[2/3] 亮度/透明度、[4] 层、[5] atlas 上下文、[6/7] 宽高；`074370` ECX=text、EDX=size，EAX 宽度，普通 ret。两者共用同一帧固定的 `resolveLabel(scope,id) -> NativeBytes | SpritePlacement`。开始绘制前解析，原生文本把实参改为稳定原文字节再跳原逻辑，绝不能把 token 交给原函数；测量同样替换 ECX。字图使用快照自己的 texture、页号、矩形、baseline、advance，不再强取 1C4490。保存恢复混合和过滤状态，保留训练 `SLOT nn (时间)` 的后缀。纹理溢出按页打包，测量与 draw 相同舍入。

八个设置页 vtable 槽 RVA `186F68 183598 18375C 188B7C 188CE4 188F04 189058 1890A4` 仅设定局部绘制上下文。为每语保留排序的别名表，JP/EN 原版通行。0360A2、037333 的 035100 包装仅替换 binding 显示。`0841EF 0847DE 0852B5` 的菜单追加、dispatch 保持 action 不变。扩展 `STORY_MELTY/REACT/MBAC/AACC/DRAMA/HEROINE12`、`ARCADE_BOSS_RUSH`、专辑、视频、章节、返回、Borderless、难度与选人标题；由一个 catalog 生成显示、说明、条件和章节目录，每语只产一份 gamemenuinfo.ini。现有 resolver 先取 Drama 再取 Boss，靠文件覆盖合并会丢键。

**S/F 类。** 不用全局 memcpy 改 GBK 指针。F 类 065572、119715 是 `8A 81 disp32` 字节循环的地址字段，保留原值，从 LOGFONTW 桥接处选字体。对 S 类分三组生成静态 adapter 清单和断言。
- 明确长度的构造不能只换地址。05EF33 后有 0C/0E/10/12h，07E9DA 后有 38/3A/3C/3Eh，096AFC 等回放角色名也逐项传长度。保持原 push，按原始指针与 return RVA 在特定 003F50 调用包装里替换为当前语言 bytes 及实际 byteCount，并保持 thiscall ret 8。原始值改动不可破坏精确长度、SSO、格式或占位符。07E9DA 一路有共享尾跳，两侧都要测。生成器用控制流到达的调用点确认类型，不能仅按前一个字节分类。
- 003D90 等 NUL 字符串构造、原生提示框及格式化输出，分别在对应调用点选择常驻文本。以原始指针和调用点组合区分同文异义；原生 EN 分支保留原文，未提供 EN 分支的补英文。格式化前校验参数表和目标容量。不得把格式描述、资源 key、玩家名送去翻译。截断只能发生在完整字符边界。
- ANSI 系统窗口另行处理。MessageBoxA IAT 16B284 的引用操作数 005A72、005D8B、0278F1、0296E3、0F3292、119507、11954D、1195AC；SetWindowTextA 16B258 的 038FBD、0F0A9C；SetDlgItemTextA 16B2B8 的 0F0ED9、0F14DB、127A69、128222、128318。仅匹配已知游戏文本或已登记的格式化来源调用 W 版，区分原生 ANSI 控件与 Unicode 控件，检查回读。早期窗口没有激活语言时保留有效原版 CP932。系统错误字符串、文件名、Steam ID 和玩家输入保持各自真实编码。禁用进程级 setlocale、ACP 替换和全局 MultiByteToWideChar 劫持。

### 6.2 三条互不混用的文本通道

1. GDI 界面及 Information 的 JP/EN 原版内容按 CP932 处理，ASCII 是其子集，不能将原版英文全文视为 CP1252。ZH 的 GBK 内容按 CP936，资源编译器对控制标识和混合编码逐段标记。`extra_text.py` 保留部分 CP932 控制数据，构建时先分词再统一每一段可见文字的编码，不要用“解码成功”猜语言。
2. 位图剧情、胜利、招式名沿用原生字库协议。`font_cn.py` 使用 `(be16+7F00h)&FFFFh` 索引，7EFFh 项，FFFFh 缺字。优先复用可用 CP932 双字节，再按 F0..F9、81..9F、E0..EF、FA..FC 等空间分配自定义码，另有 compact Latin runs。不要把全部 F0xx 当中文，也不送 GDI 解码。按所有模式一次冻结映射，过滤脚本保留 trail（特别是 5C），打包 fontSetId 和逆表。新中文字库须同时编译三份字体、正文、胜利和命令表；不从已编码 ZH 反造日文。JP/EN 使用原版相应位图排版，英文剧情可能是 CP932 全角 Latin，保留原符号、ruby、分页、语音和控制码。禁止统一 NFKC。
3. VN、Drama 和 Heroine12 使用 UTF-8 JSON → 严格 UTF-16，播放器的字体/换行测量/动态字图随快照变化。避免系统默认编码。字体 fallback 由脚本类型和实际覆盖决定，缺字时选择下一字体而非落到问号。

### 6.3 GDI 四个调用及真实字符边界

`0EEFE0` thiscall(draw,x,y,text,style,flags,escapeMode) ret 18h，EBX 初值为文本，EDX 指向当前字节，EDI+2C 为字形对象。0EF00D 可调用 0EF490 做居中。`0EF490` thiscall(font,text,literalBackslash) ret 8。0EF050 读 AL，0EF057 为 movsx ecx,al；0EF4C0 读 AL，0EF4C2 为 movsx edx,al。实际判断为 `81..9F 或 E0..FE` 进双字节分支。A0..DF 按单字节走，A1..DF 是 CP932 半角片假名及符号。永久 NOP 0EF065、0EF4D7 的八字节会吞下后一字节甚至字符串结尾。原版也未验证 trail。

|间接调用 RVA（IAT 操作数字段）|传入 uChar 的真实来源|
|---|---|
|0EF51F（0EF521）|测量普通字符。0EF4E3/E6 取两字节，0EF4EA/ED 左移 8 再 OR，0EF51B push edx。单字节走 movsx，B6 可表现为 FFFFFFB6|
|0EF571（0EF573）|0EF545 判断第二参数，0EF56C 明确 push 5Ch，表示字面反斜线，不读取第二字节|
|0EF80B（0EF80D）|0EF071/79/7D/80 将双字节拼成大端 ECX，0EF092 push ecx；0EF096 → 0EF5E0，0EF62D 再推 [ebp+8]，0EF630 → 0EF7E0。0EF805 推原参数，以零缓冲求大小|
|0EF835（0EF837）|0EF82F 同样推 [ebp+8]，0EF82A 推首次返回大小，实际写位图。与上一次字符、字体、矩阵和格式必须完全相同|

**边界钩。** 固定安装两处 16 字节跳板，取代原 NOP。0EF061..070 输入 AL、EDX=ptr、ECX=已符号扩展的单字、EBX=1。单字跳 0EF0BD 保留 5C 处理，双字跳 0EF071 让原逻辑将 EBX 置 2。0EF4D3..4E2 输入 AL、ECX=ptr、EDX=单字、[EBP-20]=1。单字跳 0EF4F6，双字跳 0EF4E3。仅在合法 lead 后读取非零且有界的 trail。CP932 用 81..9F/E0..FC 与 40..7E/80..FC；CP936 用 81..FE 与 40..7E/80..FE。核对未经映射的代码通过严格解码。无效或孤立 lead 消耗 1，记录源位置，显示有界替代符，不跨 NUL。5C 在合法双字节内部不可被当命令。保留 0EEEA0 控制解析和测量端 0EF597 的 n、@ 分支。非法尾部反斜线应在进入原解析前处理。所有对话样本必须验证 draw 消费字节序列与 measure 一致。

**宽字符桥。** `CreateFontIndirectA` 唯一调用 0EF45A，IAT 16B018。0EF400 thiscall(font,LOGFONTA*) ret 4，先还原 +8 旧对象、删除 +4 字体、释放 +C DC，然后保存新字体和 +10 高度。+0 HWND，+C HDC、+14 灰度模式、+18 横向比例、+24 MAT2、+34 TEXTMETRICA，+38 为 ascent、+6C 已是覆盖率表。保留参数高度、权重、斜体、旋转等数值字段，重建 LOGFONTW，不重解释结构体或把 UTF-16 直接写进 ANSI 字段。字体选中后按 HDC+HFONT+epoch 确认，0EF47F 在 GetDC 后先取度量，另有 119789 先 SelectObject、11979E 再取度量；不能假定所有 HDC 已选目标字体。

- 在 EXE IAT 16B014 或指定调用点包裹 GetTextMetricsA。引用操作数 04CAC8、04E899、05308D、05360A、054E68、0657C3、0EF481、0F059B、1197A0。使用临时 TEXTMETRICW，逐字段拷回 TEXTMETRICA，字节字符字段按约定编码可表示性处理，严格限制 sizeof(TEXTMETRICA)。切忌 W 结构覆写 +6C。若 +4 尚未选入，暂选对应字体后还原，避开对宿主 +8 的破坏。未登记 DC 走原函数。[GetTextMetricsW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gettextmetricsw)
- 16B01C 仅此四个点，使用 `DWORD WINAPI(HDC,UINT,UINT,LPGLYPHMETRICS,DWORD,LPVOID,const MAT2*)`。先识别 `u<=FFh` 或 `(u & FFFFFF00h)==FFFFFF00h` 为单字，取低 8 位；否则 100h..FFFFh 按高低顺序组成两个字节。禁止先截 16 位再判长度。用指定代码页、MB_ERR_INVALID_CHARS 和确切长度转单个 UTF-16 BMP 字符。A1..DF 单字只能走对应 CP932 路径。GGO_GLYPH_INDEX 保留索引。GGO_BITMAP=1、GGO_GRAY8_BITMAP=6 的输出保持原格式、矩阵、stride 和度量；只替换字符与字体。缺字应由 GetGlyphIndicesW 或预建覆盖表判定，按同一规则选择、恢复 HFONT。两次调用之间锁定同一结果。[MultiByteToWideChar](https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-multibytetowidechar) · [GetGlyphOutlineW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getglyphoutlinew)
- **原生异常路径。** 0EF80B 求大小后在 0EF814 直接调用 12E9E0，没有先处理 GDI_ERROR。且 0EF676 先按 gmBlackBoxY 作除法，0EF68C 才判断长度是否为零。需在 0EF7E0 thiscall(font,uChar,gm,out) ret 0Ch 包装或重写该小函数，先清输出，检查错误、上限、有效行距、空白和分配结果，写入失败立即配对 12E979。对空白保留 gmCellIncX。0EF66B 的 6 字节包含 cmp 和 je，跳板应先判断 size=0 或高=0 时跳 0EF79D 保留间距与释放，再照原模式分到 0EF67E 或 0EF671。测量调用失败也必须返回有效度量。不能把 GDI_ERROR 直接交原版分配，亦不能只清零 gm。
- JP 首选 Meiryo UI、Yu Gothic UI、MS UI Gothic，SHIFTJIS_CHARSET。ZH Microsoft YaHei UI / Microsoft YaHei，GB2312_CHARSET。EN 原版 ASCII/Latin 外观优先，仍覆盖 CP932 全角字符。英文 Windows 未必装日中字库，发布必须提供许可允许打包且经字符集审计的日/中 TrueType 字体或预烘焙全量字图，按需私有注册；GDI+ 和 GDI 各自验证字体加载与实际 family，保证所用轮廓格式能被目标 API 读取。不能依赖系统替换字体或把微软字体复制进 ZIP。原有 source/fonts 不视为自动满足。测量和光栅共用 font key、字号、基线；按语言、字号、DPI、字重、格式、deviceEpoch 和字符缓存。最终验收看实机缺字率、裁切、描边及 1:1 像素质量。

### 6.4 D3DX 与视频路径

`119558 → 110C20` 是唯一已定位初始化调用。检查 VA 7CDB08，先调 110B80 清理，然后 110C59 调 IAT 16B3F4 的 D3DXCreateFontA，参数为设备、12 高、6 宽、400 字重、1 级、非斜、80h charset、4、0、0、`ＭＳ ゴシック`、out VA 7CDAB0。110C36、110C41 是 push 指令，旧静态换脸换 charset 应取消。不要重跑整个 110C20，110B80 还释放队列 VA 7CDAAC。

**没有找到可归因到这只 ID3DXFont 的 DrawTextA 调用。** VA 7CDAB0 的全部绝对引用为 110C05 读出后 110C11 调 vtbl+8 Release，110C16 清零，110C32 传 out，110CC2 判空后只清队列。110CC0 由 08B263 调用。不能把其他 COM 对象上任意 `call [reg+38h]` 当成 DrawTextA。主菜单路径实际经过 GDI 字形、位图字库和自有字图。静态证据不能排除间接别名。

实现时在 110C59 做同参数 stdcall 桥，显式选择 W 字体并调用对应 D3DX9 版本的 D3DXCreateFontW。先在测试版给该返回实例加观察，按对象身份记录经由 DrawTextA/W 的 return RVA 与参数，只有实际调用才启用转码。x86 ID3DXFont 的 DrawTextA/W 为槽 14/15（+38h/+3Ch），PreloadTextA/W 为 12/13。若命中，用完整实例代理转向原始 W 方法，保持 COM 身份、引用、sprite、RECT、DT_CALCRECT、颜色和返回高度，Count=-1 保持 -1，显式字节数改成 UTF-16 单位数。代理跟随 LostDevice/ResetDevice 和最后 Release，不改共享虚表。若实机仍无调用，保留创建桥即可。详见 [D3DX9 接口顺序](https://raw.githubusercontent.com/wine-mirror/wine/master/include/d3dx9core.h) 与 [DrawText 参数](https://learn.microsoft.com/en-us/windows/win32/direct3d9/id3dxfont--drawtext)。

`069F80` 的 06A003 调 IAT 16B11C，栈参数从右到左为 104h、目标宽缓冲、-1、EBX、0、0。后续 06A025/65 调 CoCreateInstance。直接来源 06AE9B、119980，119960 来自 090E19、0DAF76、10492B。属于媒体文件名转换。资源路径来自 launcher/插件时保留 W 路径，通过原生短 ASCII 别名映射到宽路径，限制 260 宽字符和 NUL。原盘路径按 CP932，用户路径按真实来源处理；只在此调用点识别，替换旧 g_opMoviePath 的 CP_ACP 往返。不可按菜单语言把全部路径、运行库转换和用户数据改成 CP936。

## 7. 七个模式及 VS 的资源生产

### 7.1 AACC 基础

- 原版九包作只读基线。0004 的 134 组 GameText、每语 10 个 Information、_sysfont 和三份基本字库加英文大字库分开核验。英文 UI 保留原生英文路径，日文 UI 恢复原字图。ZH 覆盖保留 menu_zh、gametext_zh、training_panel_zh、preview_moves、story_generated/reviewed/corrections/lore 的校订优先级。为各语言建立独立词汇表、字形覆盖和页面宽度报告。所有提示含新增模式说明由一个构建器合成。已内嵌到 exe 的普通字符串另按附录 B 处理。
- 0007 中每语 battle 268 项，st_name 每语 40 项。用现行 story.scan 得到 JP 3095 个单元、EN 3077 个，差额全部来自 f_ciel_win 格式问题。按第 8 节修正后逐 ID 对齐，检测日文残留。scrtest99.txt 有日文测试文本，按可达性列入测试专用或翻译，不能因其出现错误改全包。剧情、胜利、结局、音效索引、人物名牌与操作提示按不同 role 生成。JP/EN 原包仅引用，修正单个错误时生成同语言增量。ZH 旧覆盖中包含 Boss 原始文本，运行时 Boss 改走专用 namespace，防止重复定义。
- 0003 指令、角色、舞台、预战卡和 0008 APM 的语言中立性以实际像素和路径核验。extra/charaselect.txt、data、bg、bgm、audio_aacc、se、movie 按消费者逐项拆，控制字、战斗定义、音乐循环信息和音频可放 common，显示字段单独输出。`extra/grp`、`arcade_revised`、`ui_mbac`、`ui_react`、`arcade_stages` 不能整目录归类。保留 `edition_ui.h` 的对象映射、屏幕布局、随机角色和演出限制，逐语替换含字图。
- 两套额外 `vs_command/{jpn,eng}` 各 8 对 DDS。两套各自的 26、27 号 × 0..3 样式逐对同字节，解码 512×80 后 alpha min=max=0。将其记为显式空白候选，查角色映射、是否应显示指令、是否用于遮蔽底包，再决定保留透明 common 占位或按原始指令生成三语卡。不能一删了之露出底包错误角色卡。已批准的空白只留一份并用别名引用。

### 7.2 无印／Re-ACT VN

当前 `vn_ingame/packages/react-story-opening` 有 344 个文件含清单，349 个 nodes、59 个 chapters，text.json 249 键并不代表全部可见对白。主线引用 data02.p，原版图像、声音、音乐仍依赖 data01.p、data00.p、10.p 等。新输入实见 `.build/react_iso/extracted/{00,01,02,03,04,05,06,10}.p`，没有实见 07..09.p。保留现有无印来源和校验信息，不以名称接近自动覆盖。

05.p 实读 179 个 EX3，68 个数字开头，另 111 个为 18 组角色 × 6 个流程条目、TEMP.EX3、WINDOW01.EX3、WINDOW01_M.EX3。后两者内名是图像/遮罩，TEMP 内名是 temp.txt。数字开头中当前章 ID 未直接用到 `08A,10,11,12,13A,13B,14A,14B,15`。逐章比较 LLIF 内文件名、提取正文、事件图和分支关系，区分整章、分章、不同版本和未使用章。不要根据 68 与 59 的差就新增 9 条路线。核对 `local_opening.py` 当前原生路线表、胜负、死亡、选择、开场、演职员表和 BGM 查找顺序。老路径丢失时从新来源按内容哈希补齐，差异保留并显式选择；缺失的 00 音轨不能从同名非音频数据猜配。

将 `story.json` 和 prologue 等文件中的行内文本、角色显示名、选择、注音、片尾字幕、标题、存读档和系统提示抽为按源脚本 PC、窗口槽、事件序号稳定定位的 message ID。命令流、战斗映射、跳转、语音时间、角色和资源引用进 common/vn。三语各放 messages、UI、credits、带字图片。识别文本内等待、嵌套标记、ruby、分页与 U+2028，按语言测量换行，禁止改脚本 PC。存档只存节点、PC、事件、既读和进度 ID。读取旧存档做兼容映射并保留原件。`MBAACC_VN_PROFILE` 仍需绝对路径与完整 manifest，禁止旧单语言包作为三语运行时隐式来源。

### 7.3 Re-ACT Arcade

- 从 05.p 取 108 个正式角色流程候选。legacy_templates.json 的 react 键共 109，含 WINDOW01.EX3，和新包非数字集合的差为 TEMP、WINDOW01_M。按文件头和控制内容分流，逐个比对旧转换器生成的改编与源。react_zh 现有 624 条按 key 对接。18 段结局在 10.p 内对应 100..115、117、118，实际全包有 35 个 MP3 和一个无扩展名条目。react_ending_zh 现有 164 个时间片。JP 需依日语录音和可靠文本转写校对，EN 逐片翻译，音频本身不能直接认作日文字幕。保留镜头和时间命令，核实帧/毫秒单位。
- 01.p 实读 24 个 WMT，检查全体满足 `size=4+count*262`，LE32 count，每行前 6 字节保留原样，后 256 字节为 NUL 截断 CP932 文本，三字段语义用旧转换及对局验证。共 344 条记录，312 有正文，GAKIHA 21 和 NEKO 11 全空。react_wins.json 现有 21 角色 302 条。NECO 10 条有正文而旧键无同名，先找映射、重复和角色支持；F_CIEL 与 p_ciel 等依稳定映射核对。不得以差值推定缺少某人的可用台词。空白和沉默台词分开计。
- 沿用 legacy_stories 的人物、头像、演出、声轨和关卡转换逻辑，渲染层改为 `compile(template, locale, translations, codec, rules)`。保留 `arcade_revised` 的模式条件和合法追加资源。追加英文必须按原生英文显示宽度、字体、换行和语音时序验收。

### 7.4 MBAC Ver.B Arcade

`source/data/legacy_templates.json` 的 mbac 为 147 个 JP 模板，mbac_zh 为 1020 个键。原样保存 JP 文本，英译逐单元生成，三语共用解析后指令图、CID 转换、舞台选择、声音、角色映射和演出修正。对 _table、_start、普通战、特殊战、ending、win 分别比对。场景指令改编与本地化分为两步，`_convert_battle_or_start/_convert_mbac_ending/_convert_mbac_win` 接收语言策略。现有 154 个 MBAC 与 150 个 Re-ACT 编译文件含别名、通用回退或派生文件，逐项登记。`common_table.txt` 可共享无语言控制内容；`common_win.txt` 绑定当前语言。展现图 ui_mbac 40 项、ui_react 35 项逐张记录带字区域，尊重原有角色与样式条件。

### 7.5 AA Boss Rush

以第 8 节为唯一输出清单来源。edition=3 与普通 AACC 分隔。story 与 win 均使用当前语言，音视频、战斗、路线和不含文字的演出图统一放 common/boss_rush。主菜单进入前按 catalog 检查两个 route 和三语必需资源，取代直接检查旧 scripts 路径。

### 7.6 Drama 与 Radio

- 实读 source/drama/transcripts 19 章（pyramid 10、ladies 9），1626 cue，ja/zh 字段齐备。radio 两章 173+174=347 cue，含 ja 和 text，后者为旧中文字段。35 条 comments 外加第一集 sign 一条，同样用 ja/text。字段存在不代表审校完成。导入统一为 jpn/eng/zh，缺少的英文按说话者、角色口吻和原音上下文翻译。场景、时钟、角色 ID、立绘、音频、视频与无字 UI 进 common；每语一个 library.json、21 章文字、姓名牌、ED 字图与字形索引、菜单提示、专辑及章节名、评论、标牌。保持同一说话者连续 cue 不闪动头像。
- `build_drama.py`、`drama_menu.py` 和 `drama_player.h` 共用一个曲目 ID 清单，播放器接受 `commonRoot + localeRoot`。禁止把旧编译器丢弃 ja 后的成品当作唯一来源。关闭时停止视频读取、清理字幕纹理、picture 和 ink_ 缓存，按 epoch 加载。暂停与退出走原生接口，沿用既有音量、响度与样本时钟。
- 新源在 `G:\Downloads\Back_Alley_Alliance_1.mp4` 和 `_2.mp4`，分别 SHA-256 `0cf9029b2f406add1edb5eec5df6f4526d8f436b0999e53600668693d9937bf8`、`daca8342289c34749b349600c88277d074a2824e09235077ed6d9a21e4363310`。两集均 H.264、640×360、30 fps、AAC 44100 Hz，起点 0，分别 22800/24300 帧，760/810 秒。原版成品为 640×360 15 fps 与 512×288 30000/1001。按解码单声道混合的 4 秒窗口，在 15、200、430、690 秒实测 `新事件时间−旧事件时间` 约 +27.80 ms、−90.43 至 −90.45 ms。第二集 746 秒窗口无有效相关，不能作为锚点。
- `drama_radio.prepare` 现写死旧日文源名，改成显式来源清单。以新版视频 PTS 为基准，新片音轨生成校准 OGG，记录源 SHA、帧数、采样数、版本、目标响度与 peak。若源 cue 在旧时间轴，仅构建时应用一次 `newMs=clamp(oldMs+{28,-90},0,duration)`，包括 cue 两端、基于旧画面的评论、标牌、章节锚点和截止时间。旧 Ep2 play_until_ms=774500，如保持同一内容应为 774410，不能自行延长到 810000。时间基准改变时更新旧 source_sha256 校验并保留 provenance。已按新片重打的时间戳不二次移动。播放器按 OGG 采样时钟取视频样本，不能再移音轨；重新核对固定画面文字、开头、中段、尾段、暂停、快进和结束。复核媒体中内嵌文字，若需本地覆盖则另建每语遮罩/字幕。

### 7.7 Heroine12

实读 site 675 个文件。`tools/builders/build_heroine12.py` 的 CHAPTER_HASHES 映射 13 话。原 JS/HTML 为日本来源，作为数据按原解析器读取，不执行站点脚本。当前 extra/heroine12 有 632 项，13 个 chapter JSON、514 章内图、35 hub、69 音频和 manifest。清单声明其中 120 章内图、18 hub 已中文化。site/image 有 515 项，差异必须按实际引用解释。日文从原图和原 JS 恢复，英文按原图无字底和译文重排，中文从既有校订和编译输出追溯，禁止用中文版覆写日文底。另核对 GIF 帧、alpha、标题卡、宫名、按钮 hover/disabled、战斗、预告、ED 及图中对话。无字素材只存一份。

共用编译后的 VM 指令、label、跳转、PC、战斗数值、语音 ID 与修复记录。把字符指令按原 reveal beat 和事件插入点转成 `textId + beatId`，每语重新映射 reveal_offsets；相同 PC 和点击等待语义，不要求相同字符数。三语各有 top_prologue、palaces、story_paragraphs、emb_display_names、yokoku_subtitles、13 话和专用图。`heroine12_player.h` 与 `heroine12_vm.h` 清理硬编码中文和只认 YaHei 的断言，按语言测试实际字体、墨迹、标点和字宽。切换后清理 fonts_、纹理、字幕和测量缓存，重进按新语言加载。保持存档和已读 ID，不按显示文本作键。

### 7.8 VS 胜利台词

沿用合并三作的功能。把原先只匹配 jpn、mbac、react 的条件补齐 eng，统一绑定非 Arcade 的 VS 2P、CPU、Team 和现有网络对战规则，禁止上次故事 edition 残留。回放、训练和 VN 是否显示按原生调用证据判定。仅在本地替换显示内容，不能改变联机 RNG、帧推进或同步状态。

`legacy_stories._merge_vs_win` 当前按文字字节去重，可能导致三语结果数不同。改为先生成不含文本的 canonical roster，以来源、人物、语义事件、对手、cond、flag、cue、重复序号和经评审的等价组为键。先确定共同顺序与可保留项，再按语言填文字。保留 `opp!=255 && (cond&3)!=0` 的排除逻辑、legacy 3→3/29、6→6/35、20→20/34、xnechaos→nechaosex、p_ciel→f_ciel、通用表规则。优先特定对手和有效声轨，按现有约束最多 99 条加 END，超出时仅有序裁通用项并报告；特定条目超限阻止构建。每语检查表数量、条件、实际分支、cue 存在性和行宽。当前生效 VS 42 表用旧 parser 计 1238 行，gakiha_win 只有 END；作为基线而非硬编码目标。缺来源时不得退入 Arcade 专项或 Boss 版本。

## 8. Boss Rush 专项审计与自动补全

### 8.1 权威来源与实际差异

PS2 `F:\MBAACC\AA_PS2_SLPM-55184\mepRofs\SCR` 共有 234 个 TXT，含 13 个文件名匹配 BOSS。逐项检查表明，**Steam 原版 0007.p 同时包含正式 10 个剧情脚本与 2 张表的 jpn、eng 文件**。十二份 jpn 全部和 PS2 同名文件逐字节相同。对十份正式脚本用 story.scan 检查 kind、ordinal、voice；将可见文字替换为占位符，去空白与整行注释再比较，两语指令序列一致。英文 137 个单元无日文假名或汉字命中，含日文注释无需误判为画面残留。story_corrections 的 137 键均有非空中文。该结果证明来源和键覆盖，不代表译文、字形和运行时已验收。

|脚本（省略 .txt）|JP 页|EN 页|ZH 键|触发与必要处理|
|---|---:|---:|---:|---|
|boss_rash_start00|6|6|6|opening 分组 00|
|boss_rash_start01|5|5|5|其余常规角色|
|boss_rash_start02|4|4|4|20 或 25，两位猫角色触发两仪式段落|
|shiki_boss_start|10|10|10|玩家 7|
|shiki_boss_rash01|11|11|11|志贵第 1 战|
|shiki_boss_rash03|12|12|12|志贵第 3 战|
|shiki_boss_rash05|21|21|21|志贵第 5 战|
|shiki_boss_rash07|20|20|20|志贵第 7 战|
|shiki_boss_rash08|28|28|28|志贵第 8 战，CG 改 XH|
|shiki_boss_end|20|20|20|只给志贵的终章，处理崩塌音效|
|总计|137|137|137|每语言同一组控制图|

`BOSSTEST.TXT` 是单独 4 页，正文逐页匹配原版 `sion09.txt:MD:1..4`。未见 boss_rush::script 和正式表路径引用，保留为研究样本，与 137 正式单元分计，不追加到可玩路线。`boss_rash_table/shiki_boss_table` 没有对白，改编一次放 common，保留原始来源哈希。原生槽 82 仅在改编表第六战转 32；不可全局把角色 82 改成 32。

|战次|1|2|3|4|5|6|7|8|
|---|---|---|---|---|---|---|---|---|
|宿主角色|59|58|73|72|85|32|53|16|
|舞台|09|09|22|22|44|44|44|58|
|志贵剧情标志|0|-1|0|-1|0|-1|0|0|
|普通剧情标志|-1|-1|-1|-1|-1|-1|-1|-1|

玩家 7 使用专表及专开场。00 分组为 0,1,2,3,4,5,6,8,14,17,18,19,22,29,30,33,34,35,51。20/25 分组为 02，其余 01。保留 shiki 与 shikiex 文件名识别，Boss 不开启普通 EX 入侵。非 7 的完成分支清对话并返回菜单，不能因找不到 ending 回落到普通 AACC。同步检查 skip/fade、continue、换边、跳过结局和 G 秋叶战后舞台恢复。

### 8.2 胜利台词

原版两语各 38 个同名 *_win.txt。当前 `prepare_boss_rush.build_victory_scripts` 从中文 shadow 的 jpn 复制，不是独立的 JP，额外派生 8 个别名，最终每套目录有 46 份胜利文件。当前 Boss scripts 总共 58 份，loose 有 56 份，46 个胜利文件在两处相同，另外十剧情中除 start02 外九份不同。旧 parser 对 Boss 46 表得到 1019 行，对 stock JP/EN 的 38 表为 864/846。以下是自动化必须明确处理的反例。

|对象|确认的问题|处理与门槛|
|---|---|---|
|eng/f_ciel_win.txt|有 18 条英文内容但无标准 TAB 分隔。前 17 条第三字段为全角 ０/１ 且与文字相连，第 18 条对手 17 的第三字段缺失。旧 parser 返回 0 行|用同序 JP 18 条为结构，按行匹配对手、条件、检查全角数字并只剥离合法第三字段。末条从 JP 明确恢复 flag=1，不丢掉开头的全角 I。保留原生无语音行为，VS 归一化时才按既有 silent 方案。重解析为 18 条，结构与 JP 一致。适用于 base、Boss、VS|
|eng/riesex_win.txt:WIN:36|原文仍是日文，10/0/0 和 Ries_W0AA21.adx。日文 ries_win 的对应条目去尾空格后相同|从英文 ries_win 同序项取得译文，要求 cue、字段和日文归一化哈希一致，仅替换该段，保留独立原 ID。重新扫可达英语日文残留|
|gakiha_win、g_akiha_win|原版两语及 PS2 的 gakiha 源 21 个旧式空文本，别名也空。Re-ACT 对应 WMT 同样全空；VS gakiha 只有 END|保留有证据的 intentional-empty，核对胜者 16 的结算分支、头像和 UI 是否正常。若原生必须有有效行，明确走无文本结算，不拿普通秋叶台词冒充。没有来源不能承诺 21 条独立对白|
|g_chaos_win|两语与 PS2 相同，旧式分行，消除换行和 ■ 后 18/18 与 f_ciel 日文相同。不能证明属于 G 混沌|隔离为错误/未使用候选，Boss 两表无此战。MBAC EX 应从自身专属胜利来源填，现有 VS 有 mbac_g_c... 行。实机若请求该名，按真实胜者与模式绑定或明确无台词，禁止错误角色替代|
|b_arc_win|原包本来存在，当前有两条|不可用 arc 的普通版覆盖|
|新增别名|b_akiha→akiha、b_aoko→aoko、b_hermes→hermes、b_mech_and_kohaku→mech_and_kohaku、b_miyako→miyako、b_warakia→warakia、b_wlen→wlen、g_akiha→gakiha|对每种语言分别解析，7 份有效源依次 20、41、5、19、25、19、26 行，最后一份明示空。别名优先引用本语 fileId，不额外复制三套文件。记录实际获胜者请求名以排除拼写偏差|

自动补全流程为读原包 → 用 JP 骨架与本语逐项对齐 → 应用经证实的格式修复 → 在同语解析别名 → 应用本模式共通的控制改编 → 逐项重编 → 用目标字库回读并比较控制图。输出按文件、键、对手、语音、素材角色和来源哈希的差异清单。文字无法从合法同源确定时产生待译单，不把机器生成结果自动标成已审。Boss 直接引用 Steam 英文的可见段落，不能直接发未改编的英文整文件。

### 8.3 美术、菜单、声音与验收

- 实际查看 jpn/map_cn16.dds 显示“G秋叶”，jpn/st_name00_16.dds 显示“远野秋叶”。jpn 的 map_cn53、58、59、72、73、85 还分别显示“远野秋叶、有间都古、瓦拉齐亚之夜、苍崎青子、白莲、琥珀与机械翡翠”。这七张地图牌和一张故事牌全部从 JP 隔离到 zh。生成器当前 `graphics=FilePac(pack/0003.p)` 指向中文包，不能再用于生成 JP。六张旧 jpn 别名牌与本次 stock 和当前 shadow 对应源都不同，不能靠哈希版本猜内容。旧 eng 六张地图牌与 stock 对应源逐项相同。
- 生成规则为 `53←03,58←08,59←09,72←22,73←23,85←35`，分别用本语言源，保持 DDS 尺寸、压缩、预乘 alpha 和构图。角色 16 的地图用 JP“G秋葉”、EN“G AKIHA”、ZH“G秋叶”，姓名牌保持原作远野秋叶身份语义，JP 取 stock jpn 03，EN 取 stock eng 03，ZH 取审核后中文 03。英文 16 的现有故事牌与 eng 03 哈希相同。原生 st_face16_00/01 都存在，保留 FC 16 及其表情，不替换肖像。32 使用原包 Hermes 的 map 与姓名美术，额外 hermes.wmt 实为四字节零，不能当胜利台词来源。
- 枚举每个 BOSS_ART 源角色的 csel_c、palette、cut、gauge face、nextstage 小图和脸、KO name、vs_color/cut/flash、vs_name00/01、vs_prf 两侧、win_chara 和 red 变体、win_name，按角色和表情检查。16 的 vs_name00/01、vs_prf 两侧、gauge face、vs_com16_0 在 stock，追加的 win_name16、ko_name16 在 extra/grp 而非 Boss 根，迁移时必须登记跨模式可见性。对 53/58/59/72/73/85 未见原版对应独立 vs_com 及 command/com_cname，现有 Boss 也没有独立 vs_command 目录。先跟踪是否请求，若出现请求且技能一致，映射本语言基础角色及 style；Boss 特有招式应另制，禁用把不存在的招式编进卡片。不能据目录缺项断言运行时必然缺图。
- 主菜单旧 Boss 两个 gamemenuinfo 均追加 GBK 中文，Drama 英文文件也有中文，主界面又优先 Drama。统一生成器为每语合并 `ARCADE_BOSS_RUSH`、`HEROINE12` 和所有额外 action，一键一值，禁止后写覆盖和丢失。建议日文“AA ボスラッシュ”、英文“AA BOSS RUSH”、中文“AA头目连战模式”，说明明确 PS2 版共八战，按实际槽宽调整。
- 三语统一把 shiki_boss_rash08 的 `CG iv_bossG` 改为 `XH 9700 1`，指向 ed_chabg97_00.png，保持显示时机；shiki_boss_end 删除单独 `SE Boss_E2AA50 1`，保留 51。原十脚本有 140 个不同 SE 引用，Steam 0005 缺 E2AA50、E2AA51、S2AA081_082、S2AA150。当前 139 个输出已覆盖除 50 外的引用，E2AA08 依 mix_collapse_voice 混音，另外三项由 PS2 补；不要再补一次独立 50。保留 8 个 BGM 文件及 audio-audit 的峰值、目标响度和哈希校验。实机分别核对剧情音频、崩塌、XH、终战进出、过场地面层和完成返回。

## 9. 分期、并行工作包与集成边界

以下是后续实施分工。每行仅该负责人可写所列文件，新公共接口先冻结。若迁移路径，先提交单独的 move-only 变更和路径映射，再在新位置编辑。任何并行任务不得写其他人的生成文件或安装目录。

|包|唯一写入范围|输出与依赖|
|---|---|---|
|A 集成与 ABI|build.cmd、source/runtime/hook.cpp、dinput8.def、README.md、source/runtime/i18n/api.h、source/patch/make_patch.py|冻结 ABI、调用约定、构建入口和 patch list，合并各模块，唯一发布 stage 的进程|
|B 账本、目录、打包|source/patch/catalog.py、source/patch/filepac.py、tools/builders/migrate_content.py、tools/package_release.py、tools/玩家说明.txt|旧树清单、规范化和目录 schema、增量导出、manifest、授权与 ZIP，先于各模式写入|
|C 文件与语言运行时|source/runtime/i18n/{overlay,language,options}.h|resolver、INI、选项、原包保护和事务，向 A 交付明确回调，不改 hook.cpp|
|D 缓存|source/runtime/i18n/{resources,info,gametext}.h|字库、纹理、场景生命周期、网络、GameText 与设备重建，依赖 C 的快照接口|
|E Windows 文字|source/runtime/i18n/{gdi,d3dx,windows_text}.h、tools/checks/check_text_native.cpp|宽字符桥、边界、字形、回放提示、字体缺失与错误注入|
|F 基础 UI|source/patch/{ui_labels,ui_textures,textures,command_textures,preview_text,extra_text,drama_menu}.py、source/runtime/i18n/menu.h、各语言 base/ui|菜单 token、字图、别名、三语提示合成、系统和训练资源，收集各模式提供的键值片段|
|G 剧情引擎与 VS|source/patch/{font_cn,story,legacy_stories,react_endings,latin_text}.py、source/runtime/edition_ui.h、各语言 base/story、vs|统一中间格式、字库分配和编码、胜利表及唯一 alias registry。其他人只交 UTF-8 槽和控制模板|
|H Boss|tools/builders/prepare_boss_rush.py、source/runtime/boss_rush.h、各层 boss_rush、tools/checks/check_boss_ha6.py|先复用 Steam 137 英文单元和日文，适配表、脚本、声音、姓名并交 G 编译|
|I 两个旧街机|tools/builders/{import_react,import_mbac}.py、各层 react、mbac|按来源提取、语义对齐、英译、结局和角色素材，G 处理共享转换器。可按两个作品再拆|
|J VN|vn_ingame 源码、研究、构建和原生检查的迁移目标及各层 vn|维护脚本 PC、路线、UI、存档与新源补齐，迁移后仅编辑新位置|
|K Drama|tools/builders/{build_drama,drama_radio}.py、source/runtime/drama_{player,video}.h、各层 drama、tools/checks/check_drama_native.cpp|三语剧本与 UI、视频、声音、时钟、字幕检查|
|L Heroine12|tools/builders/build_heroine12.py、source/runtime/heroine12_{player,vm,audio}.h、各层 heroine12、tools/checks/check_heroine12_native.cpp、audit_heroine12_*|原站解析、13 章、分句、图像、战斗和原生回归|
|M 独立 QA|tools/checks/offline_regression.py、tools/checks/check_multilang*.py、tools/checks/check_switch_native.cpp、测试基准|从原版和旧版本独立生成对照，验证 A–L 的输出，不改被测实现|

**顺序和准入。**

1. P0 冻结旧基线。A/B/M 先记录 11 文件哈希、旧版本有效路径和测试结果、两次构建可重现性；保留现有版本和存档。定义错误分类、作用域和三种编码测试样本。任何老失败要记为基线并单独处理，不能通过删除检查变绿。
2. P1 数据与运行时解耦。B 导出逐条目增量，C 在默认 ZH 下证明 835 个变更、402 个既有 loose 的最终读取等价，列出经批准的变更。G 冻结 ID 和编码接口，F 提供首批菜单表。H–L 可同时只读采集，独立写 `.build/work/<包>/<rev>`，不得各自重建全局字库。
3. P2 竖向联调。C/D/E/F 并行，A 集成 Options 第三项、持久化、三份菜单、原生 JP/EN 和中文字体、信息窗口、缓存重建、GDI、异常回滚及探针。先在测试环境证明 J→Z→E→J、Z→J 和 E→Z 的同进程切换，特别是 JP↔ZH 的 slot 不变。全部必需资源齐备前不得发布三语按钮。
4. P3 内容闭环。H 优先跑通来源齐备的 Boss，再由 I/J/K/L 补旧作、VN、广播与 Heroine12。G 在各语言文本冻结后最后一次性分配全字形、编译全部模式和 VS，F 合成唯一菜单和字图。翻译与视觉审校可以按作品、角色并行，验收基于可达 ID 与图像，而非文件计数。
5. P4 集成与发布。M 对 clean stage、ZIP 解压树和后续授权部署分别验收。A 在测试通过后一次切换构建入口；B 打包。先证明旧版本可回退，最后才进行另行获准的旧文件整理。所有阶段禁写 11 个原版文件，禁止强制终止游戏。

## 10. 验证矩阵与拒收条件

**既有基准入口。** 以下是后续执行说明，当前审计没有运行这些会生成文件或修改构建树的命令。x86 MSVC 环境，G 指上文游戏目录。迁移后入口转发到同一套断言；三语检查通过独立的只读 manifest 视图给原生 harness 提供目标目录。

```powershell
.\build.cmd --game "$G"
python tools/checks/offline_regression.py --staged --game "$G" --drama-native "$DramaCheck"
python tools/builders/build_drama.py --verify-only
python tools/builders/build_heroine12.py --verify-only
python vn_ingame/run_offline.py --rounds 3
python vn_ingame/local_opening.py --package vn_ingame/packages/react-story-opening --check .build/vn_ingame/offline_check.exe
& $DramaCheck $DramaView $DramaPreview "$G\MBAA.exe"
& $HeroineCheck $HeroineView $HeroinePreview
python tools/package_release.py --staged --game "$G" --output "$Zip"
```

连同 check_arcade_sources、check_arcade_endings、check_boss_ha6、check_dialogue_bgm、audit_heroine12_battles.cjs、audit_heroine12_glossary、VN 既有原版指令模拟和播放器检查一起执行。Heroine12 的 web-routes.json 依赖与原生预览目录一并固定。保留原始退出码、测试版本、输入 SHA、输出清单、截图与失败位置。旧检查依赖硬编码路径时迁移输入适配层，禁止用空目录、跳过检测、--allow-jp-fallback 或拷贝旧成品骗过检查。

|层级|必须完成的观察|拒收条件|
|---|---|---|
|静态和构建|原版哈希、导入归属、所有新增字节签名、200 个指针及 ASLR 重定位、三语 key 和命令骨架、835/402 对账、旧树分类、清单可重现|任何未知覆盖、未声明资产、错版、不可达回退链、活动路径含错误语言、未翻译必需 ID|
|离线原生|至少两种重定位基址；验证寄存器、ESP、返回栈、单步跳板、缺项、无权限、损坏 manifest、失败回滚和无双重释放。假 I/O 并行读取已开旧条目与切换后的新条目|非法 slot、混读、错误 EAX/ESP、旧句柄被关、字符尾越界、死锁或线程调用 D3D 不合法|
|文字|932、936、1252 和可选 UTF-8 系统区域，JP 半角 `ｱｲｳ ｶﾞ ｡｢｣`、全角、5C trail、GBK A1..DF lead、孤立 lead、控制符、英语全角、空格零轮廓、禁用系统 CJK 字体、GDI_ERROR|字符消费或 advance 不一致，问号、豆腐、越界、空白除零、控制码露出、字幕遮挡或错字体。动态字体缓存不可跨语言误用|
|同进程实机|每个区域由三种语言分别冷启动，全部六种有向转换；用左右键和手柄逐步走到第三项，连续往返至少 100 次。核对进程 PID、画面、选项焦点和帮助同页更新，退出重进、默认、取消、保存、Alt+Enter、Borderless、V-Sync 拒绝重启、Reset、丢失设备、慢读、缺字体及损坏增量|因语言重启或回标题、过期文字一帧混用、选项被其他设置覆盖、重入悬挂、GDI/USER/文件句柄或纹理数持续增长|
|场景|每语进出主菜单、标题、选人、选场、下一战、VS、招式、训练、保存/读档、按键、暂停、胜利、回放、SteamNetwork 与网络提示。采集第 5 节所有 unresolved 路径正反例|旧版串入、缓存无持有者、错误命令/名字、联机状态改变。没有真实联机条件需单独标记未验|
|七模式|VN 路线按实际 操作图全分支，Re-ACT 与 MBAC 角色路线、结局、语音，Boss 四种开场和两张表全八战、志贵结尾和非志贵返回，VS 全条件枚举，19+2 Drama/Radio 的全时间轴及 13 话 Heroine12 的文本、等待、战斗、ED 和旧存档|缺路线、错误说话者、字幕漂移、空表崩溃、语言改变玩法、章节丢失或软锁。离线自动化和实机通关分别列结果|
|交付|解压后无旧 pack/loose/extra/source、原盘、存档、调试缓存或重复资源。切换版本、撤回、再安装，检查所有 11 个原版哈希与存档内容|ZIP 不完整，升级留下可达的旧路由，回退不可用，任何原版变化或用户数据丢失|

建议调试日志每个事务写 `frame,thread,old,new,slot,epoch,deviceEpoch,menuIndex,phase,failedId,resourceCounts`，按载入阶段汇总每语各模式的 unique fileId、stock 引用、实际解析器、draw 次数和错误。对 overlay 持续抽样比较读取结果与明文 SHA。维护“已证实原版行为／已实施／离线通过／原生离屏通过／实机通过”独立列。无法通过静态数据证明的间接绘制调用、完整动态资源集合、切换并发安全和任意机器字体覆盖必须保留未验状态，不能用反汇编或截图抽样代替。

## 附录 A　x86 复核清单

用 Python pefile 映像、Capstone 5.0.7 的 CS_ARCH_X86/CS_MODE_32 检查。指令地址用 RVA 解码，绝对内存操作数保留首选 VA。IAT 引用给出的是 DWORD 位置，`FF 15` 形式的 call 起点通常需减 2。附录列出的直接调用仅表示本构建定位结果，不是完整的虚调用图。

### 定位签名与替换边界

表中 @ 后为目标 RVA，占用一个重定位 DWORD，运行时比较 B+目标。末列为原始指令的顺序后继，条件转移由正文指定。观察点不要求全部安装跳转。

|起始 RVA|字节数|原始字节或重定位目标|后继 RVA|
|---|---:|---|---|
|02835D|6|8B 81 7C 01 00 00|028363|
|028602|10|C7 81 7C 01 00 00 01 00 00 00|02860C|
|0289A8|10|85 FF 74 19 8B 87 E8 01 00 00|0289B2|
|028C70|9|55 8B EC 51 A1 @1BB170|028C79|
|028CB1|5|E8 6A B1 FD FF|028CB6|
|02977E|5|E8 2D 96 0C 00|029783|
|06A003|6|FF 15 @16B11C|06A009|
|0740F0|6|55 8B EC 83 EC 2C|0740F6|
|074370|6|55 8B EC 83 EC 14|074376|
|074F8F|5|E8 FC E6 09 00|074F94|
|074FDC|10|C7 05 @1BC368 00 00 00 00|074FE6|
|0750D8|6|8B 0D @1BF854|0750DE|
|07526D|5|BE @1CA9A0|075272|
|0769C0|6|55 8B EC 83 E4 F8|0769C6|
|08845F|5|E8 FC 74 F9 FF|088464|
|088C94|5|E8 A7 5A 09 00|088C99|
|088F5D|5|E8 4E 3A FC FF|088F62|
|0892A3|6|89 87 7C 01 00 00|0892A9|
|0893B3|5|E8 E8 56 09 00|0893B8|
|0895BB|5|E8 20 56 09 00|0895C0|
|089A51|6|89 86 7C 01 00 00|089A57|
|089CA5|5|E8 86 EA F9 FF|089CAA|
|08A022|6|8B 0D @41E974|08A028|
|08A0D6|5|E8 B5 E6 F9 FF|08A0DB|
|08A0F5|5|E8 96 E6 F9 FF|08A0FA|
|08A0FA|5|E8 91 E6 F9 FF|08A0FF|
|08A206|5|E8 D5 FD FF FF|08A20B|
|08B430|5|E8 1B ED FF FF|08B435|
|0EF061|16|3C 81 72 58 3C A0 72 08 3C E0 72 50 3C FF 73 4C|0EF071|
|0EF45A|6|FF 15 @16B018|0EF460|
|0EF47F|6|FF 15 @16B014|0EF485|
|0EF4D3|16|3C 81 72 1F 3C A0 72 08 3C E0 72 17 3C FF 73 13|0EF4E3|
|0EF51F|6|FF 15 @16B01C|0EF525|
|0EF571|6|FF 15 @16B01C|0EF577|
|0EF66B|6|83 7E 14 00 74 0D|0EF671|
|0EF7E0|6|55 8B EC 53 56 57|0EF7E6|
|0EF80B|6|FF 15 @16B01C|0EF811|
|0EF835|6|FF 15 @16B01C|0EF83B|
|0F309D|5|E8 7E FA FF FF|0F30A2|
|0F30D5|5|E8 D6 FC FF FF|0F30DA|
|0F3168|5|E8 43 FC FF FF|0F316D|
|10F2E4|8|8B 08 6A 00 50 FF 51 44|10F2EC|
|10F47E|5|8B 11 FF 52 40|10F483|
|110C59|6|FF 15 @16B3F4|110C5F|
|119DB0|9|55 8B EC 81 EC 34 01 00 00|119DB9|
|11E580|6|55 8B EC 83 EC 10|11E586|
|11E740|6|55 8B EC 83 E4 F8|11E746|
|11F410|6|55 8B EC 83 EC 10|11F416|
|11F5E0|6|55 8B EC 83 E4 F8|11F5E6|

### 设置字段的 70 处直接访问

按指令起点列出。剔除同偏移的网络对象、栈和单字节字段。检查时同时核对设置指针的来源。此表不涵盖按块复制和间接别名。

|指令|位置 RVA|
|---|---|
|cmp dword ptr [eax + 0x17c], 1|366A0 3830D 3AB51 3F55A 5EEF1 6E551 6E584 6E5D1 6E604 6E651 6E684 6E6D1 6E704 6E753 6E786 6FEF1 73A77 74F9D 7E994 8495A 85073 85096 88C5E 89B1F 8B9BE 91486 978B7 A3ACE A4C7A A4D37 A589E A5C9A A68A4 D77D0 D7C6E DA82D DBB22 DCD0F DCD9B DCE73 DD278 E0A78 E2E30 E6D8B F8839 1028AA 1028E3 102BD5 1136D4 113B13 1140FC 11538B 116AE6 116F66 11703C 117166 11DBCB 11DC48|
|cmp dword ptr [eax + 0x17c], edi|93205|
|cmp dword ptr [ecx + 0x17c], 1|A4CC4|
|mov dword ptr [ecx + 0x17c], 1|28602|
|mov dword ptr [edi + 0x17c], eax|892A3|
|mov dword ptr [esi + 0x17c], eax|89A51|
|mov eax, dword ptr [eax + 0x17c]|28C88|
|mov eax, dword ptr [ecx + 0x17c]|2835D|
|mov edi, dword ptr [eax + 0x17c]|A5829|
|mov esi, dword ptr [eax + 0x17c]|114E9E 11514A 1151FA|
|push dword ptr [edi + 0x17c]|88F50|

### 直接调用清单

根据 E8 相对位移反查的调用候选，按目标归组。对补丁位置还要匹配上表完整指令。

- 11F300（9） 753C0 753D4 753E8 753FC 75410 75424 75438 7544C 75460

- 11F410（15） 28146 288A6 2A560 2C48D 2CF86 6B27D 7691C 769F6 76B02 76D2F 9CF00 A7312 D0537 F0869 1214C4

- 11F5E0（12） 6D5FB E61DF E6230 E624E E7F9E E7FF2 E801E E8131 E8181 E819F 117ED8 119EB2

- 06B260（12） 29F46 2ACC5 2C5E6 2C6E2 32784 33F27 34897 76BA7 110125 119EE3 11F488 11FD1B

- 11FA70（1） 6B4AC

- 11FB50（3） 2BAE7 6B392 76DF5

- 0769C0（15） 3CF3F 3F649 73D56 74F2A 74F39 74F48 74F57 855B0 90CD0 9FBF0 A12A7 C32A9 DD2A8 DFF60 1078A4

- 11E740（8） 38340 3AB88 3F592 84990 88C94 A3B04 D7806 DBB5F

- 11E240（8） 383D9 3A76E 3F4E2 84AFE 88D33 A3C68 D7903 DBC38

- 11EAA0（12） 3858F 4C442 4DE69 61D9B 62625 637E5 84D24 893B3 A3DAC D7BAB DBE4B 11CB6C

- 11E580（9） 52BDC 53622 54AFB 62187 622C4 6333D 63483 11EB81 11EB96

- 11EBE0（8） 4C5A9 4DFB1 57FDA 5D4EC 84F1F 895BB A3F7A D7E0A

- 07A0D0（12） 7E891 92134 E927E E92C9 E92F7 E9325 E9BC5 E9C26 E9C82 E9CE6 E9DE7 E9E1B

- 0EEFE0（24） 4E905 51FB5 5318F 53402 53686 54F5A 62DB2 63962 658B4 96A03 97E5D 97FF4 98045 98111 9814C 98188 988CE F0390 11988F 11DFB1 129F25 12A495 12B0B0 12B0DE

- 0EF490（2） EF00D 1197AE

- 0EF7E0（1） EF630

- 110C20（1） 119558

- 069F80（2） 6AE9B 119980

- 028C70（103） 36B23 37B53 4240C 42651 4289F 42B2B 42EEC 4352D 436E8 43E0A 442DE 4461A 447F1 44B5C 44EAE 450E7 4539C 456C7 45B6C 45F83 461D5 46440 466F5 46B8C 46F21 471C1 473E7 47765 47B2E 47DD6 48020 48258 488F4 49122 4935C 4959F 49802 49CBA 4A1D9 4A3AD 4B025 4B3EE 4B668 4B88E 4BC00 4BF99 58BA5 58EDE 5966B 59900 59B34 5A584 5A7BD 5AABD 5ADCA 5B2DD 5B6AC 5B906 5BD9D 5BFDB 5C2F2 5C503 5C720 5CB4A 5DC96 5DEEA 5E18C 5E3BB 5ED63 602C7 604DE 60B44 60DFD 612BA 645C0 647BF 649C2 650B4 7EE26 7EE69 7EE9E 7F4BE 7FBAB 7FDE5 80725 900E4 98159 A41EA A4231 A4275 A42B9 D8422 D85DD D8737 D876C D87A1 D87D6 DC1F0 DC2FA DC35D DC3CB DC543 DC583

- 028790（12） 46E65 48D18 4E6F3 4E712 4F4EE 4F50D 5662B 5664A 82B8B 8A0D6 8A0F5 8A0FA

- 089080（2） 8A0D1 8A0F0

- 088E40（2） 88A9D 89CB6

- 0F7CE0（2） 85A87 8F0CB

- 0F8A50（1） 8F212

### 战斗路径的全部绝对操作数

- 185FA8（13） 6E570 6E5A3 6E5F0 6E623 6E670 6E6A3 6E6F0 6E723 6E772 6E7A5 73B02 DA8B3 DD28F
- 185FD0（15） 6E55B 6E58E 6E5DB 6E60E 6E65B 6E68E 6E6DB 6E70E 6E75D 6E790 73AB7 73AC1 DA86E DA878 DD288

## 附录 B　菜单与原始字符串迁移账本

本表逐项读回 EXE，200 个操作数中 200 个位于 HIGHLOW 重定位表。原文字面量用 RVA 标识，旧中文一列仅用于迁移核对。L 为菜单显示，F 为字体循环，S 为普通字符串。长度列为紧邻的 push imm8 候选，须核对消费者再改。

|类型|操作数 RVA|原文 RVA|原文或标识|旧中文|邻接长度|
|---|---|---|---|---|---|
|S|005A45|181F1C|%s↵↵続行しますか？|%s↵↵是否继续？||
|S|005A69|181F30|エラー|错误||
|L|03620A|1834E4|DEFAULT|恢复默认||
|L|0362B0|183508|EXIT|返回||
|L|03749A|1834E4|DEFAULT|恢复默认||
|L|037540|183508|EXIT|返回||
|L|04CC62|184550|CREATE ROOM|创建房间||
|L|04CD29|18455C|ROOM NAME|房间名称||
|L|04CDF0|1845E0|ROOM CAPACITY|房间人数||
|L|04D029|1845C8|PRIVATE SLOT(s)|私人席位||
|L|04D2A5|18465C|WIN COUNT|获胜回合数||
|L|04D458|184630|TIMER SPEED|计时速度||
|L|04D64E|1846C8|ROTATION TYPE|轮换方式||
|L|04D801|1846D8|PLAYER SKILL|玩家水平||
|L|04D9F7|184760|LATENCY|网络延迟||
|L|04EA4C|1848C4|BEGIN SEARCH|开始搜索||
|L|04EB09|18465C|WIN COUNT|获胜回合数||
|L|04ECE9|184630|TIMER SPEED|计时速度||
|L|04EF09|1846D8|PLAYER SKILL|玩家水平||
|L|04F0E9|1848F4|LATENCY FILTER|延迟筛选||
|L|055A2C|185044|BEGIN MATCHING|开始匹配||
|L|055AE9|185028|AREA SETTINGS|地区设置||
|L|055C49|185074|RP SETTINGS|排位积分设置||
|L|055DE9|1850BC|CONNECTION FILTER|连接筛选||
|L|056009|18514C|COMPLETION RATE|完赛率||
|L|056169|185138|TRAINING STANDBY|训练中等待||
|S|05EF36|185654|マッチング中|正在匹配|12|
|S|05EF42|185644|マッチング中・|正在匹配.|14|
|S|05EF54|185630|マッチング中・・|正在匹配..|16|
|S|05EF66|185670|マッチング中・・・|正在匹配...|18|
|F|065572|185B08|ＭＳ ゴシック|Microsoft YaHei||
|S|07E9DD|1865B8|相手との通信状態を確認しています。しばらくお待ちください|正在确认与对手的通信状态，请稍候|56|
|S|07E9E9|1865F4|相手との通信状態を確認しています。しばらくお待ちください・|正在确认与对手的通信状态，请稍候.|58|
|S|07E9F8|186630|相手との通信状態を確認しています。しばらくお待ちください・・|正在确认与对手的通信状态，请稍候..|60|
|S|07EA0A|186670|相手との通信状態を確認しています。しばらくお待ちください・・・|正在确认与对手的通信状态，请稍候...|62|
|L|0838A1|186860|VERSUS|对战模式||
|L|084215|18684C|ARCADE|故事模式||
|L|0842BB|186868|TRAINING|训练模式||
|L|084318|1868DC|OPTION|选项||
|L|084375|1868E4|RANKING|排行榜||
|L|0843D2|183B74|NETWORK MODE|网络对战||
|L|08448C|1868EC|RETURN TITLE|返回标题||
|L|0844E9|1868FC|EXIT GAME|退出游戏||
|L|08459B|1868A4|PLAYER VS PLAYER|玩家对战||
|L|0845FF|1868B8|PLAYER VS CPU|挑战电脑||
|L|084663|1868C8|CPU VS CPU|电脑互战||
|L|0846C7|1868D4|REPLAY|观看录像||
|L|08478F|184F28|RETURN|返回||
|L|084F3C|186908|MAIN MENU|主菜单||
|S|085084|1869A8|ゲームを終了します、よろしいですか？|确定要退出游戏吗？||
|S|0850A7|186930|タイトル画面へ戻ります、よろしいですか？|确定要返回标题画面吗？||
|L|086D4E|186BE8|DIFFICULTY|难度||
|L|086DB8|186BA0|EASIEST|最易||
|L|086DF5|186BA8|EASY|简单||
|L|086E32|184680|NORMAL|普通||
|L|086E6F|186BB0|HARD|困难||
|L|086EAC|186BB8|HARDEST|最难||
|L|086F08|186C2C|DAMAGE LEVEL|伤害倍率||
|L|086F72|186C3C|LOWEST|最低||
|L|086FAF|186C44|LOW|低||
|L|087029|186BF4|HIGH|高||
|L|087066|186BFC|HIGHEST|最高||
|L|0870B9|18465C|WIN COUNT|街机获胜回合数||
|L|0871F0|186C6C|WIN COUNT(VS)|对战获胜回合数||
|L|087327|184630|TIMER SPEED|计时速度||
|L|087391|186C94|INFINITY|无限||
|L|08753C|186CEC|BGM VOLUME|音乐音量||
|L|0875A6|185188|OFF|静音||
|L|0876FD|186D04|SE VOLUME|音效与语音||
|L|087767|185188|OFF|静音||
|L|087AC9|186CB0|STAGE ANIMATION|场景动画||
|L|087D21|186CCC|CHARACTER FILTER|角色滤镜||
|L|087F40|186D10|REPLAY SAVE|录像保存||
|L|087FAA|186D24|MANUAL|手动||
|L|087FE7|186D8C|AUTO|自动||
|L|08803A|186D9C|VIEW FPS|显示帧率||
|L|088134|186DA8|FRAME RATE|帧率||
|L|088292|186D6C|SCREEN FILTER|画面滤镜||
|L|08838C|186DF4|SELECT LANGUAGE|语言||
|L|0883F6|186E0C|JAPANESE|旧为简体中文，改回 JAPANESE||
|L|088433|186E18|ENGLISH|英语||
|L|088486|186DB4|KEYBOARD SETTING|键盘设置||
|L|0884E3|186DC8|CONTROLLER SETTING|手柄设置||
|L|0885A4|186DE8|RESOLUTION|分辨率||
|L|088715|186E5C|SCREEN MODE|显示模式||
|L|0887BC|186E20|WINDOW|窗口||
|L|08880F|186E30|V-SYNC|垂直同步||
|L|088909|186E38|CHANGE SCREEN|应用画面设置||
|L|0889CA|1834E4|DEFAULT|恢复默认||
|L|088A27|183508|EXIT|返回||
|S|089B30|186EEC|V-Sync変更の反映のためにゲームを再起動してよろしいですか？|为使垂直同步设置生效，是否重启游戏？||
|S|091499|1869A8|ゲームを終了します、よろしいですか？|确定要退出游戏吗？||
|S|096962|187450| 「フォルダが存在しません」| 「文件夹不存在」|27|
|S|096970|187404| 「リプレイファイルが存在しません」| 「录像文件不存在」|35|
|S|096AFF|18742C|シオン|紫苑|6|
|S|096B64|1874AC|アルクェイド|爱尔奎特|12|
|S|096BC6|1874A4|シエル|希耶尔|6|
|S|096C28|1874BC|遠野秋葉|远野秋叶|8|
|S|096C8A|18747C|翡翠|翡翠|4|
|S|096CEC|187474|琥珀|琥珀|4|
|S|096D4E|187484|翡翠＆琥珀|翡翠＆琥珀|10|
|S|096DB0|187500|遠野志貴|远野志贵|8|
|S|096E12|187514|有間都古|有间都古|8|
|S|096E74|1874D0|ワラキアの夜|瓦拉齐亚之夜|12|
|S|096ED6|1874E8|ネロ・カオス|尼禄·卡奥斯|12|
|S|096F38|187554|吸血鬼シオン|吸血鬼紫苑|12|
|S|096F9A|18756C|暴走アルクェイド|暴走爱尔奎特|16|
|S|096FFC|187528|赤主秋葉|赤主秋叶|8|
|S|09705E|187540|メカヒスイ|机械翡翠|10|
|S|0970C0|1875B0|七夜志貴|七夜志贵|8|
|S|097116|1875C4|弓塚さつき|弓冢五月||
|S|09713E|187590|レン|莲||
|S|097166|1875A0|完全武装シエル|完全武装希耶尔||
|S|09718E|18760C|ネコアルク|猫姬||
|S|0971B6|187620|蒼崎青子|苍崎青子||
|S|0971DE|1875E0|白レン|白莲||
|S|097206|1875F0|ネコアルク・カオス|混沌猫姬||
|S|09722E|187660|軋間紅摩|轧间红摩||
|S|097256|187674|遠野秋葉（制服）|远野秋叶（制服）||
|S|09727E|187630|リーズバイフェ|莉兹拜斐||
|S|0972A6|187650|ロア|罗亚||
|S|0972CE|1876D0|ネコ＆メカヒスイ|猫姬＆机械翡翠||
|S|0972F6|1876EC|琥珀＆メカヒスイ|琥珀＆机械翡翠||
|S|09731E|187690|両儀式|两仪式||
|S|097343|1876AC|真祖アルクェイド|真祖爱尔奎特||
|S|097365|187698|不明なキャラクター|未知角色||
|S|097865|187698|不明なキャラクター|未知角色||
|S|097E13|187830|リプレイファイルのバージョンが違います|录像文件版本不匹配|255|
|S|097E3E|187890|親フォルダが存在しません、一度ファイルメニューを終了させてください|上级文件夹不存在，请先关闭文件菜单||
|S|097E45|187870|フォルダが存在しません|文件夹不存在||
|S|097E52|1877E0|ファイルが存在しないか、不明なファイルです|文件不存在或为未知文件|255|
|S|098862|187900|一つ上のフォルダへ|返回上一级文件夹||
|S|09DE23|187AE4|リプレイファイルのサイズが大きすぎる|录像文件体积过大||
|L|0A33B0|187C9C|CONTINUE|继续||
|L|0A3474|187DCC|COMMAND LIST|出招表||
|L|0A34D1|187DC0|VIEW SCREEN|查看画面||
|L|0A352E|186DB4|KEYBOARD SETTING|键盘设置||
|L|0A358B|186DC8|CONTROLLER SETTING|手柄设置||
|L|0A366F|187DE8|RESET ROUND|重播本回合||
|L|0A36FE|187DDC|NEXT ROUND|下一回合||
|L|0A3765|187D88|PREVIOUS ROUND|上一回合||
|L|0A3826|187D6C|RETURN REPLAY FILE SELECT|返回录像列表||
|L|0A38D6|187DAC|CHARACTER SELECT|角色选择||
|L|0A39C6|1853F0|RETURN MAIN MENU|返回主菜单||
|L|0D3FAB|188B18|REPLAY TIME DISPLAY|录像计时显示||
|L|0D4097|188B04|REPLAY TYPE|录像类型||
|L|0D41BD|188AD8|REPLAY SLOT|录像槽位||
|L|0D4305|1834E4|DEFAULT|恢复默认||
|L|0D43B6|184F28|RETURN|返回||
|L|0D48FB|188BC4|ENEMY ACTION|对手动作||
|L|0D4BDA|188BA4|ENEMY DEFENCE|对手防御||
|L|0D4DAD|188C88|ENEMY DEFENCE TYPE|防御类型||
|L|0D4F2D|188C64|AIR RECOVERY|空中受身||
|L|0D5100|188C44|DOWN RECOVERY|倒地受身||
|L|0D532E|188C24|THROW RECOVERY|拆投||
|L|0D5596|188CBC|REDUCE DAMAGE|减伤输入||
|L|0D5716|1834E4|DEFAULT|恢复默认||
|L|0D57C5|184F28|RETURN|返回||
|L|0D63F5|188DD8|BATTLE SETTING|对战设置||
|L|0D64B9|188DA4|ENEMY STATUS|对手状态||
|L|0D66A7|188DB4|ENEMY SETTING|对手设置||
|L|0D6768|188D7C|DUMMY SETTING|训练假人设置||
|L|0D67CB|188D8C|DUMMY RECORDING SLOT|假人录制槽位||
|L|0D6930|188E40|DUMMY RECORDING START|开始录制动作||
|L|0D6A83|188E58|TRAINING DISPLAY|训练信息显示||
|L|0D6BD6|187DCC|COMMAND LIST|出招表||
|L|0D6D29|186DB4|KEYBOARD SETTING|键盘设置||
|L|0D6DCF|186DC8|CONTROLLER SETTING|手柄设置||
|L|0D6F22|187DC0|VIEW SCREEN|查看画面||
|L|0D7075|187DAC|CHARACTER SELECT|角色选择||
|L|0D7165|1853F0|RETURN MAIN MENU|返回主菜单||
|L|0D7230|188E18|RETURN NETWORK MENU|返回网络菜单||
|L|0D72A1|188E2C|RETURN TO THE ROOM|返回房间||
|L|0D73D7|188724|RESTART|重新开始||
|L|0D747D|187C9C|CONTINUE|继续||
|L|0D91DB|188F6C|LIFE|体力||
|L|0D9377|188FE8|MAGIC CIRCUIT|魔术回路||
|L|0D9531|188FCC|GUARD GAUGE|防御槽||
|L|0D96CA|188FB0|GUARD QUALITY|防御强度||
|L|0D98BE|188F94|COUNTER HIT|破招命中||
|L|0D9ACB|188FF8|CRITICAL HIT|致命一击||
|L|0D9C11|1834E4|DEFAULT|恢复默认||
|L|0D9CC0|184F28|RETURN|返回||
|L|0DA21B|1890F4|ATTACK DISPLAY|攻击数据||
|L|0DA309|1890CC|INPUT DISPLAY|输入显示||
|L|0DA44F|1834E4|DEFAULT|恢复默认||
|L|0DA4FE|184F28|RETURN|返回||
|L|0DB869|189178|ONCE AGAIN|再战一场||
|L|0DB906|187DAC|CHARACTER SELECT|角色选择||
|L|0DB964|189184|SAVE REPLAY|保存录像||
|L|0DB9F3|1853F0|RETURN MAIN MENU|返回主菜单||
|S|0F0A7D|18A0A4| 起動メニュー| 启动菜单|13|
|S|107786|18AF08|BGデータが正常に展開できません、データのバージョンが古い可能性があります|无法正常展开背景数据，数据版本可能过旧||
|S|10EAE6|18B14C|Direct3Dオブジェクトが作成できませんでした|无法创建 Direct3D 对象||
|S|10EC57|18B178|ディスプレイアダプタ情報が取得できません|无法获取显示适配器信息||
|S|10ED1E|18B1A4|この環境ではDirect3Dが使用できません|当前环境无法使用 Direct3D||
|F|119715|185B08|ＭＳ ゴシック|Microsoft YaHei||
|L|12982C|18B9F4|YES|是||
|L|129881|18B9F8|NO|否||
|L|12994F|18CC44|  OK  |确定||

## 附录 C　原版和旧中文影子包的 SHA-256 基线

仅 stock 的 11 项属于原版保护范围。legacy zh 的 4 项用于复核迁移前生效版本。以下为本次直接哈希结果。

|范围|文件|字节|SHA-256|
|---|---|---:|---|
|stock|MBAA.exe|1912832|11270cf2da851054aa6c1bff309d50b042429abd936dca5df833bcd1de5e6c46|
|stock|steam_api.dll|186560|0bdba265a140a963464b4fad889d7a8dede05aba8c914ab2e83026255b6a2f41|
|stock|0000.p|495186170|bc21a9c96ba23a37798f8a542183899dc400cd49cd9088c15bece65ed6cb5ade|
|stock|0001.p|97224340|40076ce24ae9dacb4543f61419c54cdb77432d9da2b596c7e91fa6c40c4948fd|
|stock|0002.p|943801016|ed53798ffa17485f952d274286e05238bc749bbf82d51ec9a2614c49d5d0d113|
|stock|0003.p|150481705|848fc09e2a5839f2a37256e025ade49161c564b59b0f5e013d6e841623fcb31e|
|stock|0004.p|5124271|39b3df9df78689b638642f10e9981a12624079869fc89a463a6549ae41b972ce|
|stock|0005.p|341850274|54fa007cdffff36503bbf593e243197095f36e78e608d646b7f03a8b679c1868|
|stock|0006.p|41332|92f5cb97c629055348c4a0d99812581e7d47ff7b76e08761ab7a8e621d78dee0|
|stock|0007.p|64583467|f37f47a23deaf29146397b4c27002c2fded5b1a57786d475f41aa3f13cd09d5c|
|stock|0008.p|129996439|a311012b47e22ab9e13bdd44ca3fb830a7a3b4f8659855f2e68337732fed2a2b|
|legacy zh|0003.p|167173512|d2225b002b1fc829beb6ce2fe6251e6798127afcc7bdb1363598e70969984eff|
|legacy zh|0004.p|5847303|e09607d91e129cf72b61585621e72302b74cf20726fb77d49992afb765d6c6a1|
|legacy zh|0007.p|64530210|e8877dda71b16f28b19312f48c4919d8b2c9e6cbcb526b9b8a6af5804aa3037e|
|legacy zh|0008.p|129996439|457936fee83d57a9ada427c33a9fca1c84c1920c26d93573f0790e2755456898|
