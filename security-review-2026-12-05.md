# jsoncpp-00.11.0 安全审查报告

日期：2026-12-05　基线：`main` @ `a1051ea`（工作区另有未提交的 `AGENTS.md` / `README.md` 改动）
性质：只读审查，未改动任何源码、脚本或构建文件。

> 2026-12-05 补记：`review-report.md` 已按用户决定删除，下文对它的引用仅作历史记录；
> 相关缺陷的现状以 `UPSTREAM-BACKPORTS.md` 为准。

## 0. 结论

- 没有发现内存破坏类高危漏洞（越界读写、UAF）。解析器边界检查完整，默认配置下探针未触发任何库内崩溃。
- **最严重的问题在门禁脚本而不是库里**：`run_test_oldgcc.bat` 的行结构会吞掉单个矩阵格的失败，单元格失败时仍打印 `PASSED` 并返回 0（S1）。整个旧 gcc 矩阵实际上不具备拦截能力。
- 库侧共有 7 个中危问题：单引号字符串静默截断（L1）、默认配置下深嵌套输入触发未声明异常（L2）、`stackLimit` 与实际栈大小无关（L3）、嵌入 NUL 绕过 `failIfExtra`（L4，已知未修）、非法 UTF-8 原样放行且输出不转义（L5）、数组下标补洞的资源耗尽（L6，本 fork 回移引入）、模糊测试入口基本空转且无任何构建接入（L7）。
- 文档与现状脱节 3 处：`AGENTS.md` 声称 CMake 保持 C++03，实际 `build/` 是 C++11；`review-report.md` 的 L6 实际已修但记为未修；CI / devtools 残留上游死代码与令牌。

证据标注：**【实测】** 为本次用独立探针（仓库外临时目录，VS2019 x64 `/O2 /MT /std:c++14 /utf-8`）运行得到；**【推断】** 为按代码阅读得出、未运行验证。

## 0.1 处置状态（2026-12-05 修复轮）

修复后全部门禁：src / dist / flat 各 **169**，VS2005 x86+x64 各 **145**，旧 gcc 7 格（C++98 **145** / C++11 **169** / C++17 **170**），`run_test_extra` PASSED，`_copies_check` DIFF_COUNT=0，CMake 全量重建 EXIT=0（单元 169 + reader/writer 69×3）。新增的回归测试已对着修改前的 `json_reader.cpp` / `json_value.cpp` / `json_writer.cpp` 分别编译运行过，恰在对应测试上失败。

| ID | 状态 | 说明 |
|---|---|---|
| S1 | 已修 | `:row` 现在聚合每格结果；修复后矩阵真实通过 |
| L1 | 已修 | 本地永久分叉；`singleQuotedStringKeepsDoubleQuote` |
| L2 | 不改行为 | 上游与既有测试 `defaultStackLimitIs256` 固定为抛异常；改为在 `reader.h`、README 写明，示例加 `try/catch` |
| L3 | 文档 | `reader.h`、README 写明栈开销前提 |
| L4 | 已修 | 两个 reader 都把缓冲区内的 NUL 当语法错误；`embeddedNulIsNotEndOfStream` |
| L5 | 不改行为 | 输入不校验 UTF-8、输出不转义均为上游行为；README 新增"Handling untrusted input"说明 |
| L6 | 不改行为 | 上游 1.10 行为；README 写明下标需先做范围检查 |
| L7 | 已修 | 键名对齐上游 #1730，加 `validate()` 中止与 `stackLimit` 位；`allSettingsAndSmallStackLimit` |
| S2 | 已修 | `meson.build` 对 MSVC 加 `/utf-8`（未实际运行 meson 验证） |
| L8 | 已修 | 旧 `Reader` 的扫描起点前移；`legacyCommentsAfterValueScanLinearly` |
| L9 | 已修 | `validate()` 报告 0 / 大于 17 / 非整数的 precision；`precisionIsValidated` |
| L10 | 撤回 | 上游 #1502 的测试 `parseComment` 明确要求此处报错，保持与上游一致 |
| L11 | 已修 | 溢出下标饱和为越界，`make()` 抛 `LogicError`；`pathIndexOverflowIsOutOfRange` |
| L12、L13 | 不改行为 | 上游设计 / 已知分叉 |
| L14、L15、L16、L17 | 未处理 | 均为既有上游取舍或前置条件，本轮不动 |
| L18 | 部分已修 | L1、L2、L4、L5、L7 已修（L7 即上游 #1706）；L3、L8 判断收益太小，有意不修 |
| S3 | 已修 | 参数越界、NUL 截断、reader 泄漏 |
| S4 | 已修 | `gen_copies.bat` 转 CRLF |
| S5 | 已修 | `subprocess` 参数列表，不再拼 shell 字符串 |
| S6 | 已修 | `io.open(..., encoding="utf-8")` |
| S7 | 未处理 | 保留上游默认值；`AGENTS.md` 改为如实说明默认是 C++11 |
| S8、S9 | 已处理（2026-12-05 第二次提交） | 按用户决定删除：`appveyor.yml`（含令牌）、`.travis.yml` 与 `.travis_scripts/`、Python 2 专用脚本（`test/pyjsontestrunner.py`、`test/generate_expected.py`、`doxybuild.py`、`devtools/{antglob,batchbuild,licenseupdater}.py` 及其 json 配置）；`CONTRIBUTING.md`、`dev.makefile`、`.gitattributes` 中的引用同步清理。`CTestConfig.cmake`、`dev.makefile` 其余目标与 `devtools/{fixeol,tarball}.py` 未动 |
| S10 | 误报撤回 | 审查时误以为 `src-flat/` 在 `src/` 下；中途加的 `-prune` 是死代码，已还原脚本 |
| S11 | 已修 | 示例检查 `argc` 并加 `try/catch` |
| D1 | 已修 | `AGENTS.md` 更正 configure 说明与测试数 |
| D2 | 已修 | `review-report.md` 更新 L 状态并注明行号过期 |
| D3 | 部分已修 | README 新增安全指引；`GIT_TAG main` 未改 |
| D4、D5 | 未处理 | `CONTRIBUTING.md` 与 `stdint.h.BAK` 留待决定 |
| D6 | 部分已修 | `.gitignore` 加 `/.zcode/`；`test/data` 产物未动 |

## 1. 审查范围与方法

| 范围 | 方式 | 覆盖程度 |
|---|---|---|
| `src/lib_json/*.cpp`、`json_tool.h`、`json_valueiterator.inl`、`include/json/*.h` | 逐行通读 | 全量，约 9000 行 |
| 根目录 `*.bat` / `*.sh` / `*.py`、`CMakeLists.txt` 及子目录、`meson.build`、`.gitattributes`、`.gitignore` | 通读 | 全量 |
| `src/jsontestrunner/main.cpp`、`src/test_lib_json/{fuzz,jsontest}.*`、`gate/*.cpp`、`example/*` | 通读 | 全量 |
| `src/test_lib_json/main.cpp`、`bench/*.cpp` | 关键字扫描（文件/进程/不安全函数）+ 局部阅读 | 未逐行 |
| `test/*.py`、`devtools/*.py`、`doxybuild.py`、`.travis*`、`appveyor.yml`、`dev.makefile` | 通读 | 全量 |
| `README.md`、`AGENTS.md`、`CONTRIBUTING.md`、`review-report.md`、`UPSTREAM-BACKPORTS.md` | 对照代码核对 | 部分（`UPSTREAM-BACKPORTS.md` 只核对了头部） |

**未覆盖**：调试构建（`/MTd`、`_DEBUG`）行为；`JSON_USE_EXCEPTION=0`、`JSON_NO_INT64`、x87 的运行时行为；`JSONCPP_USE_SECURE_MEMORY` 构建；旧 gcc / VS2005 门禁未实际运行；未做 ASan/UBSan/模糊测试；未与上游 master 做逐行差异比对（"上游继承"的判断依据是代码形态与 `review-report.md` 的记载）。

## 2. 发现汇总

| ID | 严重度 | 位置 | 问题 | 来源 |
|---|---|---|---|---|
| S1 | **高** | `run_test_oldgcc.bat:67-68` | 矩阵格失败被吞，门禁假通过 | 本仓库脚本 |
| L1 | 中 | `json_reader.cpp:2090-2094` | 单引号字符串遇内嵌 `"` 静默截断 | 疑为上游继承 |
| L2 | 中 | `json_reader.cpp:1373-1375`、`180-182` | 默认配置下超深度抛异常而非返回错误 | 上游设计，文档与示例缺失 |
| L3 | 中 | 同上 | `stackLimit` 不考虑线程栈大小，可被配置成真栈溢出 | 上游继承 |
| L4 | 中 | `json_reader.cpp:1581-1583`、`335-337` | 嵌入 NUL 绕过 `failIfExtra` | 已知（review-report #5），仍未修 |
| L5 | 中 | `json_reader.cpp:960`、`json_writer.cpp:309-358`、`388-463` | 不校验 UTF-8；输出不转义 `<`/`</script>`/U+2028 | 上游继承 |
| L6 | 中 | `json_value.cpp:942-951`、`916-922` | `operator[](ArrayIndex)`/`resize()` 按下标补洞，无上限 | **本 fork 回移 #1611 引入** |
| L7 | 中 | `src/test_lib_json/fuzz.cpp:380-389` | 9/11 个开关键名写错（多了尾部 `_`）成空操作；无任何构建接入模糊测试 | 上游继承 |
| S2 | 中 | `meson.build` | MSVC 下无 `/utf-8`，违反项目自己总结的平台规则 1 | 【推断】 |
| L8 | 低-中 | `json_reader.cpp:383-391` | 旧 `Reader` 同链注释二次方耗时 | 上游 #1689 只修了 `OurReader` |
| L9 | 低 | `json_writer.cpp:219-231`、`1568-1570` | `precision=0`（及小数位模式下的小精度）静默毁数据，`validate()` 不拦 | 上游继承 |
| L10 | 低 | `json_reader.cpp:1866`、`532` | 键与冒号之间的注释被拒，报错误导 | 上游继承 |
| L11 | 低 | `json_value.cpp:1685-1691` | `Path` 数字下标无溢出检查，回绕到错误元素 | 上游继承 |
| L12 | 低 | `json_writer.cpp:206-213`、`json_reader.cpp:799-803` | 非有限浮点默认输出 `1e+9999` / `null`（非标准 JSON，NaN 静默变 null）；`1e999` 被接受为 inf | 上游设计 |
| L13 | 低 | `json_reader.cpp:2526-2540` | `ecma404Mode()` 仍接受前导零 `01`、默认不拒重复键 | 已知永久分叉 |
| L14 | 低 | `assertions.h:38-51`、`json_value.cpp:931-960` | `JSON_USE_EXCEPTION=0` + `NDEBUG` 下类型断言被编译掉，错误类型下标变野指针解引用；门禁只编译不运行 | 上游继承 |
| L15 | 低 | `value.h:1311-1317` | `front()`/`back()` 对空容器解引用 `end()` | 上游继承，有前置条件说明 |
| L16 | 低 | `json_writer.cpp:1147`、`json_value.cpp:395`、`414` | 写出、拷贝、析构均无深度限制，程序构造的深层 `Value` 栈溢出 | 【推断】上游继承 |
| L17 | 低 | `json_value.cpp:143`、`155`、`825` | `reinterpret_cast<unsigned*>` 读写 `char` 缓冲、访问非活动联合体成员（严格别名/类型双关） | 上游继承 |
| L18 | 低 | `review-report.md` L4/L5/L7/L8 | 已知未修项仍在：`copyPayload` 异常安全、`insert` 自别名、`CZString` 浅拷贝赋值、`computeDistance` 奇异迭代器 | 已知 |
| S3 | 低-中 | `src/jsontestrunner/main.cpp:241-276` | 读 `argv[argc]`（NULL）构造字符串，三种参数组合崩溃 | 上游继承 |
| S4 | 低 | `gen_copies.bat` | 工作区为纯 LF，违反 `.gitattributes`（`*.bat eol=crlf`）与全局规范 | 本仓库脚本 |
| S5 | 低 | `test/runjsontests.py:28`、`109`、`130` | `os.popen` 拼接 shell 命令，可执行路径未加引号；向源码树 `test/data` 写产物 | 上游继承 |
| S6 | 低 | `amalgamate.py:35` | 以系统 locale 解码源文件（本机 GBK）再按 UTF-8 编码；当前库源码全 ASCII，属潜伏问题 | 上游继承 |
| S7 | 低 | `CMakeLists.txt:81`、`src/lib_json/CMakeLists.txt:174` | `BUILD_WITH_CXX_11` 默认 ON；`install` 把 `.obj` 装进 libdir | 上游继承 |
| S8 | 低 | `appveyor.yml`、`.travis.yml`、`CTestConfig.cmake`、`dev.makefile` | 死 CI 残留：上游加密 GitHub 令牌、源码内 configure（已被 `PreventInSourceBuilds` 禁止）、向 my.cdash.org 提交、无校验下载、`rsync --delete` | 上游继承 |
| S9 | 低 | `test/pyjsontestrunner.py`、`test/generate_expected.py`、`devtools/*.py`、`doxybuild.py` | Python 2 专用或依赖已删除模块（`dircache`、`cgi`），在仓库唯一支持的 Python 3.13 下不可运行 | 上游继承 |
| S10 | -- | `reformat.sh` | **误报，已撤回**：`src-flat/` 在仓库根目录，是 `src/` 的同级目录，`find src` 本来就不会进入它 | -- |
| S11 | 低 | `example/readFromStream/readFromStream.cpp:20` | 未检查 `argc` 即读 `argv[1]`；自带用法注释 `./readFromStream` 即崩溃 | 上游继承【推断】 |
| D1 | 中 | `AGENTS.md:16` | 声称保持 C++03，但给出的 configure 命令不带 `-DBUILD_WITH_CXX_11=OFF`；实测 `build/CMakeCache.txt` 中 `BUILD_WITH_CXX_11=ON` 且无 `CMAKE_CXX_STANDARD` | 本仓库文档 |
| D2 | 低 | `review-report.md` 第三节 | L6 记为未修，实际 `Comments::has/get` 已有边界检查（`value.h:874-878`、`json_value.cpp:1544-1550`）；各行号已过期 | 本仓库文档 |
| D3 | 低 | `README.md:54`、`29` | FetchContent 示例固定到移动分支 `GIT_TAG main`；`JSONCPP_USE_SECURE_MEMORY` 作为特性列出但无 ABI 警告；全文无安全使用指引 | 本仓库文档 |
| D4 | 低 | `CONTRIBUTING.md` | 上游原文：引用不存在的 `jsontest` 可执行文件与 `test_complex_01.json` 示例、Travis 链接 | 上游继承 |
| D5 | 低 | `include/json/stdint.h.BAK` | 微软版权头文件（"ALL RIGHTS RESERVED"，P.J. Plauger）被纳入 MIT/公有领域仓库；无任何引用 | 上游继承 |
| D6 | 低 | `.gitignore`、`test/data/` | 未忽略 `.zcode/`（当前显示为未跟踪）；`test/data` 内残留 `.actual` / `.rewrite` / `.process-output` 产物 | 本仓库 |

## 3. 详细发现

### 脚本与构建

#### S1【高】`run_test_oldgcc.bat` 单格失败不传播

`run_test_oldgcc.bat:67-68`：

```bat
for %%S in (%STDS%) do call :cell %LABEL% "%GXX%" %%S
endlocal & exit /b 0
```

`:cell` 失败时 `exit /b 1`，但 `:row` 不检查循环内的 errorlevel，无条件 `exit /b 0`；主循环 `if errorlevel 1 set "FAILED=1"` 永远收不到失败。

**【实测】** 用相同结构做最小复现：第一格打印 `[FAILED]`，`:row` 仍返回 `0`。后果是任一（编译器 × 标准）格编译失败或测试不通过时，脚本会打印 `[FAILED] ...`、随后再打印 `[RESULT] old-gcc matrix PASSED` 并以 0 退出。这是三个旧 gcc 工具链的唯一门禁，等同于该矩阵没有回归保护。其余 `run_test*.bat` 的同类结构（块内 `call` + `if errorlevel 1`）经核对是正确的。

#### S4 `gen_copies.bat` 行尾

**【实测】** `git ls-files --eol`：索引 `i/lf`、工作区 `w/lf`、属性 `eol=crlf`；文件 0 个 CRLF / 31 个 LF。其余 9 个 bat 工作区均为 CRLF。该脚本被 5 个门禁通过 `call` 调用，且含 `goto` 与多个标签；LF 行尾下 cmd 的标签寻址在跨 512 字节缓冲边界时有已知缺陷。当前能跑通，但属于脆弱状态，也不符合 `.gitattributes` 与全局规范"bat 一律 CRLF"。

#### S3 `jsontestrunner` 越界读参数

`src/jsontestrunner/main.cpp:241-276`：`--json-checker` / `--json-config` / `--json-writer` 分支先 `++index` 再直接 `Json::String(argv[index])`，没有 `index < argc` 判断，读到标准保证为 NULL 的 `argv[argc]`。

**【实测】**（`/O2`，VS2019 x64）：

| 命令行 | 结果 |
|---|---|
| `jsontestrunner.exe --json-checker` | 访问冲突，`0xC0000005` |
| `jsontestrunner.exe --json-writer` | 崩溃 |
| `jsontestrunner.exe --json-checker --json-writer` | 崩溃 |

同文件其他小问题：`readInputTestFile`（`:69-70`）用 `text = buffer` 构造，遇嵌入 NUL 截断；`parseAndSaveValueTree`（`:146-156`）解析失败路径泄漏 `reader`。仅测试工具受影响。

#### S5 `test/runjsontests.py` 命令拼接

`runjsontests.py:28` 用 `os.popen(cmd + ' 2>&1')`，`:109` 把可执行路径**不加引号**、输入路径加引号后拼成 shell 命令。仓库路径含空格时 CTest 目标直接失败；路径含 cmd 元字符时被解释执行。另外 jsontestrunner 把 `.actual` / `.rewrite` 写在输入文件旁，`:130` 再写 `.process-output`，三者都落在源码树 `test/data/` 内（当前已有残留）。

#### S7 / S8 / S9 / S10 构建与工具残留

- `CMakeLists.txt:81` 默认 `BUILD_WITH_CXX_11=ON`（与 D1 相关）；`src/lib_json/CMakeLists.txt:174` 的 `install(TARGETS ... OBJECTS DESTINATION ${CMAKE_INSTALL_LIBDIR})` 会把 `jsoncpp_object` 的 `.obj` 原始目标文件装进 libdir。
- `appveyor.yml`：在源码目录执行 `cmake ... .`，已被 `include/PreventInSourceBuilds.cmake` 以 `FATAL_ERROR` 禁止，配置必然失败；文件内仍有上游的 `deploy.auth_token.secure` 加密令牌，并配置为 `master` 分支打 tag 时部署。`.travis.yml` 及其脚本指向已停运的 Travis，`travis.install.linux.sh` 无校验下载 ninja、`pip3 install meson` 不锁版本。`CTestConfig.cmake` 把结果提交到上游 `my.cdash.org` 的 `jsoncpp` 项目。`dev.makefile` 的 `dox` 对同级目录 `rsync --delete`，`sign` 下载上游 tarball。
- `test/pyjsontestrunner.py`、`test/generate_expected.py` 使用 `file()` / `xrange` / `types.DictType`；`devtools/antglob.py` 依赖已删除的 `dircache` 与 `basestring`；`devtools/batchbuild.py` 用 `unicode` 与 `cgi`（3.13 已删除）；`licenseupdater.py`、`doxybuild.py` 依赖前者。`doxybuild.py` 还要求仓库根有 `version` 文件（实际由 CMake 生成到 `build/`），并 `shutil.rmtree('dist/doxygen')`。`devtools/tarball.py:52` 的 `extractall` 无路径过滤。这些脚本在当前环境全部不可运行。
- `reformat.sh` 的 `find src -name '*.cpp'` 会覆盖生成树 `src-flat/json/`，使生成物与 `gen_copies.py` 输出不一致，直到下次重新生成。

#### S2 `meson.build` 缺 `/utf-8`

`meson.build` 对 MSVC 未加 `/utf-8`。按 `AGENTS.md` 记录的平台行为 1，这会使测试源码里的 `\u` 转义按系统代码页（GBK）落地，中文 Windows 上的 WideString 类测试会失败。另外 `:17` 写的是 `license : 'Public Domain'`，与 `LICENSE`（MIT 或公有领域）不完全一致。**【推断】**，未实际运行 meson。

### 库：解析

#### L1 单引号字符串静默截断【中】

`json_reader.cpp:2090-2094`（`OurReader::decodeString(Token&, String&)`）在循环体内遇到第一个 `"` 即 `return true`。该函数本应只处理以 `"` 为界的双引号串，但 `readStringSingleQuote()`（`:1799-1820`）会把含 `"` 的单引号串标记为"需要解码"并送入同一函数，于是内嵌的双引号成了提前终止符。

**【实测】** `allowSingleQuotes=true`，输入 `{'a"b': 'c"d', 'x': 'y', 'k"': 'v"'}` → 解析成功，结果 `{"a":"c","k":"v","x":"y"}`。键与值都被截断且无任何报错；不同的原始字符串可能折叠成同一个键。上游 master 的同一函数形态相同，应为上游继承。

#### L2 默认配置下超深度输入抛异常【中】

`json_reader.cpp:1373-1375`（`OurReader`）与 `:180-182`（旧 `Reader`）在 `JSON_USE_EXCEPTION=1`（默认）下调用 `throwRuntimeError("Exceeded stackLimit in readValue().")`。

**【实测】** 默认设置的 `CharReader::parse()` 解析 300 层 `[[[...]]]`（约 600 字节）抛出 `Json::RuntimeError`；调用方未捕获即 `std::terminate`。而 `CharReader::parse` 的接口注释（`reader.h:259-276`）只说"返回 false 表示出错"，仓库示例 `example/readFromString/readFromString.cpp:23-29` 与 `example/readFromStream/readFromStream.cpp:22-26` 都是不带 `try/catch` 的 `if (!reader->parse(...))` 写法。对不可信输入，这等价于一个稳定的进程终止。`JSON_USE_EXCEPTION=0` 时本 fork 已改为返回错误（`:1376-1383`），两种配置行为不一致。

#### L3 `stackLimit` 与栈大小无关【中】

`stackLimit` 是纯计数上限，不知道调用线程的栈有多大。

**【实测】** VS2019 x64 `/O2 /MT`，主线程默认 1MB 栈，`stackLimit=1000000`：3500 层解析成功；4000 层栈溢出崩溃（`0xC00000FD`）。折算每层约 260 字节，默认上限 256 层约占 67KB。由此**推断**：在 64KB 栈的工作线程 / fiber 上，即使不修改默认值，深嵌套输入也会真实栈溢出而非走到异常；调试构建与 C++03 构建的每层开销只会更大。文档（`reader.h:329-333`）只说"超限会抛异常"，没有提示栈大小的前提。

#### L4 嵌入 NUL 绕过 `failIfExtra`【中，已知】

`json_reader.cpp:1581-1583`（`OurReader::readToken` 的 `case 0:`）与 `:335-337`（旧 `Reader`）把 NUL 字节当作流结束。

**【实测】** `failIfExtra=true`：

| 输入 | 结果 |
|---|---|
| `{"a":1}` + NUL + `garbage` | 解析成功 |
| `{"a":1}` + NUL + `"bad"` | 解析成功 |
| `{"a":1}x` | 正确报 `Extra non-whitespace` |

即长度受限缓冲区里 NUL 之后的内容对所有校验不可见，可用于对不同解析器隐藏数据。这是 `review-report.md` II.5，状态"仍未修"，本次确认问题仍在。

#### L5 不校验 UTF-8，输出不转义【中】

- **输入侧**【实测】：`"\xC0\x80\xED\xA0\x80\xFF\xE4\xB8"` 解析成功，7 个原始字节原样进入 `Value`（过度长编码、CESU-8 代理对、截断序列、`0xFF` 全部接受）。`\u` 转义路径的代理项校验（本次实测有效）因此只保护了一半：直接写入原始字节的畸形 UTF-8 不经检查，RFC 8259 的"MUST be UTF-8"在读取端不成立。
- **输出侧**【实测】：默认 `emitUTF8=false` 把上述内容改写成 5 个 `U+FFFD`——往返后数据被静默改写；`emitUTF8=true` 则原样透传，输出不保证是合法 UTF-8。
- **嵌入风险**：`writeQuotedStringToSink`（`json_writer.cpp:388-463`）不转义 `<`、`>`、`&`；`emitUTF8=true` 时 U+2028/U+2029 也原样输出（【实测】`"</script>\xE2\x80\xA8 x & <y>"` 两种模式均含未转义的 `</script>`）。这是合法 JSON，但若使用方把输出直接嵌进 HTML `<script>` 或 `eval`，就构成 XSS。库本身没有为此提供选项，`README.md` 也没有任何提示。

#### L6 数组下标补洞的资源耗尽【中，本 fork 引入】

`json_value.cpp:942-951`：`operator[](ArrayIndex)` 为了保持数组稠密，会把 `size()` 到 `index` 之间的空洞逐个插入为 null（`resize()` 同理，`:916-922`）。这是回移上游 #1611 的行为变更；回移之前 `arr[n] = x` 只占一个节点。

**【推断】** 未实测。`v[4000000000u] = 1` 现在要分配约 40 亿个 map 节点（数百 GB），结果是长时间挂起后 `std::bad_alloc`，或 `JSON_USE_EXCEPTION=0` 下 `abort()`。数组下标来自不可信输入是常见写法（`arr[root["idx"].asUInt()]`），因此这是一条由兼容性回移引入的拒绝服务路径。

#### L8 旧 `Reader` 同链注释二次方耗时

`json_reader.cpp:383-391`：旧 `Reader::readComment` 每读一条注释都从 `lastValueEnd_` 重新扫到注释起点；上游 #1689 的修复（`lastValueHasAComment_`，`:1666-1678`）只落在 `OurReader`。旧 `Reader::parse` 默认 `collectComments=true`。

**【实测】** 输入 `"1"` + N 条 `/**/`（无换行）：

| N | 旧 `Reader` | `CharReader` |
|---:|---:|---:|
| 10000 | 0.061 s | 0.000 s |
| 20000 | 0.252 s | 0.000 s |
| 40000 | 1.006 s | 0.001 s |
| 80000 | 4.413 s | 0.003 s |

N 翻 4 倍耗时翻约 16 倍；320KB 输入耗时 4.4 秒，外推 1MB 输入约 45 秒。带换行的注释因 `containsNewLine` 提前返回而不受影响。接口已标记废弃，故定为低-中。

#### L10 键与冒号之间的注释被拒

`json_reader.cpp:1866`（`OurReader::readObject`）与 `:532`（旧 `Reader`）用不跳注释的 `readToken(colon)` 读冒号。

**【实测】** `allowComments=true` 时 `{"a" /*x*/ : 1}` 与 `{"a" //c⏎ : 1}` 均报 `Missing ':' after object member name`（位置指向键，误导）。同一位置 `readArray` 已通过 `skipCommentTokens()` 处理了类似情形。

#### L11 `Path` 下标回绕

`json_value.cpp:1685-1688`：`index = index * 10 + ArrayIndex(*current - '0')` 无溢出检查；`:1690-1691`、`:1718-1720` 对非法路径静默忽略。

**【实测】** 对 `["zero","one"]`，`Path("[4294967296]").resolve()` 返回 `"zero"`，`Path("[4294967297]")` 返回 `"one"`——越界下标回绕成合法下标。

#### L13 `ecma404Mode()` 的偏差

**【实测】** `ecma404Mode` 下 `[1,]`、`{"a":1,}`、`1 //c`、`1 2` 被正确拒绝，但 `01` 被接受（ECMA-404 不允许前导零）。该模式把 `rejectDupKeys` 设为 false，默认模式下 `{"a":1,"a":2}` 解析为 `{"a":2}`（后者【实测】）。两者都是已知的有意分叉，但模式名称会让人以为它是严格一致的。

### 库：写出与数值

#### L9 `precision` 设置可静默毁数据

`json_writer.cpp:219-231` 把 `precision` 直接传给 `%.*g` / `%.*f`；`:1568-1570` 只对大于 17 的值做钳制；`validate()`（`:1596-1612`）只检查键名。

**【实测】**：

| precision | 模式 | 输入 | 输出 |
|---:|---|---:|---|
| 0 | significant | `123456.789` | `1e+05` |
| 0 | significant | `0.000123456789` | `0.0001` |
| 0 | decimal | `1e-07` | `0` |
| 1 | decimal | `1e-07` | `0.0` |

无任何告警。

#### L12 非有限浮点

**【实测】** 默认写出 `{"inf":1e+9999,"nan":null,"ninf":-1e+9999}`；`useSpecialFloats=true` 时为 `Infinity` / `NaN`。前者不是合法 JSON，后者 NaN 被静默替换成 null；读取端 `1e999`、`1e310` 被接受为 inf（`json_reader.cpp:799-803`），而 `1e-999` 被拒绝——溢出与下溢处理不对称。属于上游既有设计，列出供知悉。

### 库：配置与潜在问题（低）

- **L14**：`JSON_USE_EXCEPTION=0` 时 `JSON_ASSERT` 退化为 `assert`（`assertions.h:38-40`），`NDEBUG` 下被编译掉。此时对非数组 `Value` 调用 `operator[](ArrayIndex)`（`json_value.cpp:931-936`）等会按 `value_.map_` 解释一个整数或 double 位模式。`run_test.bat` 与 `run_test_vs2005.bat` 对该配置只做编译门禁，没有任何运行时用例。
- **L15**：`front()`/`back()` 对空数组/空对象解引用 `end()`，仅有文档前置条件，无运行时检查。
- **L16**【推断】：写出（`writeValue` 递归）、`Value` 拷贝构造与析构都没有深度限制；解析器有 `stackLimit`，所以经解析得到的 `Value` 安全，但程序自行构造的深层 `Value` 会在写出、拷贝、析构时栈溢出。
- **L17**：`duplicateAndPrefixStringValue` / `decodePrefixedString`（`json_value.cpp:143`、`155`）通过 `reinterpret_cast<unsigned*>` 读写 `malloc` 得到的 `char` 缓冲；`value_` 联合体的非活动成员被反复读写。主流编译器均按预期工作，属严格别名规则下的未定义行为。`src/lib_json/CMakeLists.txt:230-233` 启用了 `-Werror=strict-aliasing`，但没有捕获到这两处。
- **L18**：`review-report.md` L4（`copyPayload` 先释放后深拷贝，`bad_alloc` 时悬垂，现为 `json_value.cpp:452-455`）、L5（`insert` 移动自别名）、L7（`CZString::operator=` 浅拷贝，`:283-287`）、L8（`computeDistance` 奇异迭代器）经核对代码仍未修。L1 项 `/*/` 也【实测】仍在（`1 /*/` 在默认设置下解析成功；`failIfExtra=true` 时会被报出）。

#### L7 模糊测试入口空转【中】

`src/test_lib_json/fuzz.cpp:380-389`：

```cpp
builder.settings_["allowComments_"] = ...          // 正确键名是 "allowComments"
builder.settings_["strictRoot_"] = ...
builder.settings_["allowDroppedNullPlaceholders_"] = ...
builder.settings_["allowNumericKeys_"] = ...
builder.settings_["allowSingleQuotes_"] = ...
builder.settings_["failIfExtra_"] = ...
builder.settings_["rejectDupKeys_"] = ...
builder.settings_["allowSpecialFloats_"] = ...
builder.settings_["allowTrailingCommas_"] = ...
```

9 个键名多了尾部下划线，而 `parseCharReaderSettings`（`json_reader.cpp:2345-2445`）对未知键静默忽略，所以这 9 个开关永远是默认值；实际只有 `failIfExtra` 与 `collectComments` 会随输入变化。`allowSingleQuotes`、`rejectDupKeys`、`allowSpecialFloats`、`stackLimit` 这些最值得模糊的分支从未被覆盖——L1 的截断缺陷正好落在 `allowSingleQuotes` 分支里。此外 `LLVMFuzzerTestOneInput` 只是被编进 `jsoncpp_test`（`src/test_lib_json/CMakeLists.txt:6`、`meson.build:82`），没有任何 libFuzzer/AFL 驱动或目标，也没有任何门禁运行模糊测试。

### 文档

- **D1**：`AGENTS.md:16` 称 CMake 构建"保持 C++03（`BUILD_WITH_CXX_11=OFF` / `CMAKE_CXX_STANDARD=98`）"，但同一段给出的 configure 命令不带该选项，`CMakeLists.txt:81` 默认值为 ON。**【实测】** 现有 `build/CMakeCache.txt`：`BUILD_WITH_CXX_11:BOOL=ON`，无 `CMAKE_CXX_STANDARD`。即当前门禁实际编译的是 C++11 而非文档所述的 C++03，"146 tests" 的预期也可能对不上。
- **D2**：`review-report.md` 第三节把 L6（`Comments::has/get` 越界）列为未修，实际 `value.h:874-878` 与 `json_value.cpp:1544-1550` 都有边界检查；该节引用的行号（如 `:463-466`、`:1399-1403`）已全部过期。
- **D3**：`README.md:54` 的 FetchContent 示例使用 `GIT_TAG main`，依赖方会跟随移动分支；`:29` 把 `JSONCPP_USE_SECURE_MEMORY` 作为可回移特性列出，但该宏会改变 `Json::String` 的类型，库与使用方定义不一致即 ODR/ABI 破坏，README 未提示；全文没有针对不可信输入的使用指引（见 L2、L4、L5）。
- **D4**：`CONTRIBUTING.md` 是上游原文，提到的 `jsontest` 可执行文件（本仓库为 `jsontestrunner_exe`）和 `test_complex_01.json` 示例（本仓库已改名为 `legacy_test_*`）都不存在。
- **D5**：`include/json/stdint.h.BAK` 是微软 Visual Studio 的 `stdint.h` 副本，文件头写明 "Copyright (c) Microsoft Corporation. All rights reserved" 与 "P.J. Plauger. ALL RIGHTS RESERVED"。它不被任何代码引用，也不会被安装（`include/CMakeLists.txt` 只匹配 `json/*.h`），但其许可条款与仓库的 MIT/公有领域声明不兼容。
- **D6**：`.gitignore` 未覆盖 `.zcode/`（`git status` 显示为未跟踪，内含会话计划文件）；`test/data/` 内有 `test_array_08.*`、`test_object_05.*` 等门禁运行残留（已被忽略规则覆盖，但放在源码树里，见 S5）。

## 4. 与既有台账的关系

| 既有记录 | 本次状态 |
|---|---|
| review-report II.5（NUL 绕过 `failIfExtra`） | 仍未修，已实测确认（L4） |
| review-report L1（`/*/`） | 仍未修（L18） |
| review-report L4、L5、L7、L8 | 仍未修（L18） |
| review-report L6 | **已修**，台账未更新（D2） |
| review-report 其余条目（#1–#4、#6–#10、L2、L3） | 抽查未见回退：代理项校验、`asUInt64` 边界、数字语法、`emitUTF8` 控制字符转义均实测有效 |

## 5. 建议的处理顺序

1. **S1**：`:row` 检查循环内的单元格结果并向上传播。在此之前，旧 gcc 矩阵的"通过"不能作为回归依据。
2. **L1、L4**：都是几行以内的解析器修正，且直接影响数据完整性。
3. **L2 / L3**：至少在 `reader.h` 与 README 写明 `parse()` 会抛异常、`stackLimit` 以栈大小为前提，并给示例加 `try/catch`。
4. **L7**：修正 `fuzz.cpp` 的键名并接入一个真正的模糊测试目标，这会同时覆盖 L1、L4、L5 这类输入侧问题。
5. **L6**：评估是否给补洞加上限或在文档中明确风险。
6. **S4、D1、D2、S8**：低成本的环境与文档清理。
