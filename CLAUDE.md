# jsoncpp-00.11.0 项目须知

本目录是 jsoncpp 0.0.11.0,从上游 master 手工回移了部分代码与测试(如 decodeDouble 的溢出处理、WideString 测试),并非原版。版本控制是 SVN(父目录 H:\Work\BetterCpp-src 为工作副本)。维护约定详见全局记忆(jsoncpp-maintenance-conventions)。

## 三份库副本,改一处必须同步另外两处

- `src/lib_json/` — 主副本,CMake 构建用它
- `dist/jsoncpp.cpp` + `dist/json/json.h` — amalgamate 合并版(amalgamate.py 生成)
- `src-flat/json/` — 扁平化副本(头文件改本地包含,StdAfx 禁用)

三个 `run_test*.bat` 分别验证这三份。改库代码后三份都要更新,并跑三个 bat 确认。

## 构建与测试

- `build_all.bat`(本目录)— VS2019 devenv.com 全量重建 CMake 构建(Debug|x64),日志写 build-log.txt。构建后自动跑单元测试(JSONCPP_WITH_POST_BUILD_UNITTEST=ON),测试失败会以 error MSB3073 ×N 的形式刷屏,**那不是编译错误**,看日志里的 "Testing xxx: FAILED" 和 "N/122 tests passed" 才是真相。
- `run_test*.bat` — 独立测试脚手架,VS2019 cl /MTd,各自编译一份库副本 + src/test_lib_json 测试,输出到 _test*/。自包含,随时可跑。
- 从 git-bash 调用这些 bat 一律用**绝对路径** + `MSYS2_ARG_CONV_EXCL="*"` cmd /c。

## 两个已实测确认的平台行为(写测试前务必知道)

1. **MSVC 必须带 /utf-8**。main.cpp 是 UTF-8 无 BOM;不带 /utf-8 时 \u 转义会转成 GBK 字节,而 jsoncpp 按 UTF-8 处理字符串,WideString 类测试必挂(并伴随 C4819)。CMakeLists.txt 的 MSVC 分支已加 /utf-8,三个 bat 也都带 /utf-8,新增构建配置时别漏。
2. **数值上溢行为随 CRT 链接方式变化**:`istringstream >> double` 解析 "1e999" 恒置 failbit,但 /MT(d) 存 0.0、/MD(d) 存 +inf(/MD 的实际值还取决于目标机 VC++ Redistributable 版本)。所以 overflow 测试(numericOverflowHandling / legacyNumericOverflowHandling)写成"成功则必须 +inf,失败则必须报 is not a number"的容差形式,**不要**再用 #if _MSC_VER 二分。

## 环境事实

- VS2019 在 **C** 盘:`C:\Program Files (x86)\Microsoft Visual Studio\2017\Enterprise`(VS2010 才在 D 盘,别记混)
- cmake 在 `D:\Apps\cmake\bin\cmake.exe`(3.28)
- Python 3.13:`C:\Program Files\Python313\python3.exe`(CMake 的 readerwriter 测试用它)
- devenv /Out 日志是 GBK,用 Python 解码后 grep;直接 grep 原始字节会漏

## 不要做的事

- `build/` 是 CMake 构建目录,不要手工改其中的生成物;构建一律用 build_all.bat。需要换生成器/选项时,删掉 build/ 整个重新配置,不要在原目录上改 CMakeCache。
- 编辑含中文注释的源码用 fileencoding MCP 工具(带行尾容错),不要用裸 Edit/Write。
