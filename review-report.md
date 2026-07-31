# jsoncpp-00.11.0 全库代码评审报告

日期：2026-07-30
范围：方案 B（全库通用排查）——核心源码 `src/lib_json/`（json_reader.cpp / json_value.cpp / json_writer.cpp / json_tool.h / json_valueiterator.inl）+ 公共头文件 + 三份库副本同步核对。
方法：4 个独立查找代理（reader / value / writer / 副本同步）+ 人工逐行复核全部核心源码 + 对抗性验证 + 与本地 upstream master（`D:\work\aicode\jsoncpp-master`，HEAD b5ab350）逐条对照。

## 一、三份库副本同步核对结论：同步，无功能性偏差

对每对副本做了去注释、去全部空白后的内容哈希比对（include 路径差异先行剥离）：

| 内容 | src/lib_json vs src-flat | src/lib_json vs dist |
|------|--------------------------|----------------------|
| json_reader.cpp / json_value.cpp / json_writer.cpp | 完全一致 | 完全一致 |
| json_tool.h / json_valueiterator.inl | 完全一致 | 完全一致 |
| version/allocator/forwards/json_features/value/reader/writer/assertions 头文件 | 完全一致 | 完全一致 |
| config.h | 完全一致 | 见下注 |

注：`dist/json/json.h` 的 config.h 段缺少 `JSONCPP_CXX_STD_11` 定义块，但该定义块存在于合并版头部前言（dist/json/json.h:76-83）和 `dist/json/json-forwards.h:82`，且在所有使用点之前，三份副本预处理结果等价。属编排差异，非缺陷；下次重新生成 dist 时建议保持一致以免误导后续比对。

## 二、确认缺陷（按严重程度排序）

### 1.【高】十进制精度模式下数值被静默改小 / 输出非法 JSON —— 上游已修

- 位置：`src/lib_json/json_writer.cpp:153-164`（valueToString(double,…) 中去零与补 ".0" 的顺序），配合 `src/lib_json/json_tool.h:119`（fixZerosInTheEnd）
- 缺陷：`precisionType=decimalPlaces` 时先 strip 尾部零、后补 ".0"。
  - `StreamWriterBuilder b; b["precisionType"]="decimal"; b["precision"]=2;` 写 `Json::Value(10.0)`：`%.2f` → "10.00" → 去零 → "10." → 输出 **"10."**，严格 JSON 非法（jsoncpp 自己能读回，其他解析器拒绝）。
  - `precision=0` 时 `Json::Value(10.0)`：`%.0f` → "10" → 去零 → "1" → 补 ".0" → **"1.0"，数值被改小 10 倍**；`Json::Value(0.0)` → "0" → 全部剥光 → 补 ".0" → **".0"**，非法 JSON。100.0 → "1.0" 同理。
- 上游状态：master 已修——把补 ".0" 移到 strip 之前，fixZerosInTheEnd 增加 precision 参数与 `begin != (end-2)` 守卫。
- 修复思路（C++03）：照抄 master 两处改动即可，均为 C++03 代码：调整 valueToString 中两个 erase 的顺序；fixZerosInTheEnd 加 `unsigned precision` 形参（为 0 时返回 end-2 保留整数部分）。

### 2.【高】StyledWriter / StyledStreamWriter 截断含内嵌 NUL 的对象键 —— 上游已修

- 位置：`src/lib_json/json_writer.cpp:492`（StyledWriter）、`:711`（StyledStreamWriter）
- 缺陷：objectValue 分支用 `valueToQuotedString(name.c_str())`（strlen 计长）。键可合法含 `\u0000`（CZString 按长度存储）。`root[String("a\0b",3)]=1;` 时 FastWriter/BuiltStyledStreamWriter 输出完整键 `"a\u0000b"`，StyledWriter 只输出 `"a"`；两个键 "a\0b"、"a\0c" 会输出重复的 `"a"` 键。
- 上游状态：master 已修（`valueToQuotedString(name.c_str(), name.size())`）。
- 修复思路（C++03）：改用同文件已有的 `valueToQuotedStringN(name.data(), static_cast<unsigned>(name.length()))`，与 BuiltStyledStreamWriter 一致。

### 3.【中】裸 "-" 被解析为数字 0

- 位置：`src/lib_json/json_reader.cpp:560`（Reader::decodeNumber）、`:1598`（OurReader::decodeNumber）
- 缺陷：符号后不检查是否有数字。解析 `[-]`：readNumber 一无所获，token 为 "-"，decodeNumber 跳过 '-' 后循环体不执行，value=0，decoded = 0，parse 成功。
- 上游状态：master 同样未修（既有宽松行为）。
- 修复思路：循环前检查 `current == token.end_`（无数字）则转 decodeDouble（流解析 "-" 必失败 → 报 "is not a number"）。

### 4.【中】Reader::parse(std::istream&) 在 0xFF 字节处静默截断

- 位置：`src/lib_json/json_reader.cpp:113`
- 缺陷：`std::getline(is, doc, static_cast<char>(EOF))`，(char)EOF 即 0xFF。流中任何 0xFF 字节被视为输入结束：`"1\xFFgarbage"` → doc="1" → parse 成功，尾部被静默忽略。仅影响已弃用的 Reader；现代 parseFromStream 走 rdbuf 不受影响。
- 上游状态：master 同样未修。
- 修复思路：改用 `OStringStream s; s << is.rdbuf();`（与 parseFromStream 相同写法）。
- **处置（2026-07-31）：评估后决定不修。** 已按此思路实现并跑通特征测试，但实测发现该改动会改变行为——当 0xFF 落在字符串（或注释）内部、且闭合符号在 0xFF 之后时（如 `["a\xFFb"]`），旧实现被 getline 截断成未闭合字符串 → 解析失败；改成读全文后，被旧 Reader 宽松地接受（原样保留 0xFF 字节）→ 解析成功。即"失败 → 成功"，方向更宽松，且只影响本就非法（含 0xFF）的输入。鉴于：该接口已弃用、0xFF 在合法 JSON 中永不出现、且改动需与上游永久分叉——性价比不足，已撤回代码改动。**保留 characterization 测试 `ReaderTest/parseStreamWithFFByte` 持续盯防**：该测试钉住当前"0xFF 截断"行为（`["a\xFFb"]` 经流输入被截断成 `["a` → 解析失败），一旦将来回移 rdbuf 修法或改动取流逻辑就会失败，逼维护者做有意识决定；测试失败多半意味着 #4 已被修，需同步更新本条目。

### 5.【中】长度限定缓冲区中的内嵌 NUL 被当作流结束，failIfExtra 失效

- 位置：`src/lib_json/json_reader.cpp:301`（Reader::readToken）、`:1285`（OurReader::readToken）
- 缺陷：getNextChar 在 end_ 处和内嵌 '\0' 处都返回 0，`case 0` 一律 tokenEndOfStream。对 9 字节缓冲 "1\0garbage" 且 failIfExtra=true 调用 parse：NUL 被当作文档结束，后续 7 字节垃圾被静默接受。
- 上游状态：master 同样未修。
- 修复思路：readToken 取字符前先判 `current_ == end_`，仅此时才 tokenEndOfStream；内嵌 NUL 落入 default → tokenError。

### 6.【中】asInt64 / asUInt64 对 realValue 的范围断言在 2^63 / 2^64 边界失效 → UB

- 位置：`src/lib_json/json_value.cpp:712`（asInt64）、`:733`（asUInt64）
- 缺陷：`InRange(d, minInt64, maxInt64)` 中 `double(maxInt64)` 向上舍入为 2^63，`double(maxUInt64)` 为 2^64，故 `Json::Value(9223372036854775808.0).asInt64()`、`Json::Value(18446744073709551616.0).asUInt64()` 通过断言后做越界 double→整数转换（UB；MSVC 得到 INT64_MIN/0x8000000000000000）。同文件的 isInt64()/isUInt64() 用严格 `<` 比较，行为自相矛盾。
- 上游状态：master 同样未修（asInt64 只加了 minInt64 精确值断言）。
- 修复思路：realValue 分支改用与 isInt64()/isUInt64() 相同的严格比较（`< double(maxInt64)` / `< maxUInt64AsDouble`）。
- **已修（2026-07-31）：** 三份副本的 realValue 断言均改为严格 `<`（对齐 isInt64/isUInt64），回归测试 `ValueTest/asInt64UInt64Boundary`（修复前失败、修复后通过），三个 run_test*.bat 全绿。

### 7.【中低】Path::make 类型不符时不中止，release 构建野指针解引用

- 位置：`src/lib_json/json_value.cpp:1627-1645`
- 缺陷：`// Error: node is not an array` 只是注释。`Json::Value root(42); Json::Path(".[0].name").make(root);`：release 下 operator[](ArrayIndex) 的断言被编译掉，value_.map_（实为整数 42）被当作 map 指针调 lower_bound → 崩溃/堆损坏。debug 下断言救场。
- 上游状态：master 同样未修。
- 修复思路：类型不符时 throwLogicError（与库内其他失败路径一致）。
- **已修（2026-07-31）：** `Path::make` 两处空 `// Error:` 占位改为 throwLogicError，三份副本同步，回归测试 `ValueTest/pathMakeTypeMismatch`，三个 run_test*.bat 全绿。

### 8.【中低】emitUTF8=true 原样输出控制字符 → 非法 JSON

- 位置：`src/lib_json/json_writer.cpp:315-316`
- 缺陷：emitUTF8 分支对 switch 未匹配的字符一律 `result += *c`，0x00-0x1F（除 \b\f\n\r\t）原样进入输出。`b["emitUTF8"]=true` 写含 `\x01` 的字符串 → 输出含裸控制字符，jsoncpp 自己也读不回。
- 上游状态：master 同样未修。
- 修复思路：emitUTF8 分支仅放行 >= 0x20 的字符，< 0x20 仍走 `\u00XX`。

### 9.【中低】代理对第二半截不校验是否低代理 → 静默产生错误码点

- 位置：`src/lib_json/json_reader.cpp:709-713` 与 `:1789-1793`（OurReader）
- 缺陷：`"\uD800\u0041"` 解码为 U+10041 而非报错；孤立低代理 `"\uDC00"` 直接进 codePointToUTF8 输出 3 字节 CESU-8（非法 UTF-8）。
- 上游状态：master 同样未修。
- 修复思路：校验 surrogatePair ∈ [0xDC00,0xDFFF]，否则 addError；低代理孤立出现同样报错。

### 10.【低】"+5"、 "-.5" 等非 JSON 数字被接受

- 位置：`src/lib_json/json_reader.cpp:1243-1250`（'+' 分支）、readNumber 整数部分可为空
- 缺陷：默认设置下 `+5` → 5、`-.5` → -0.5，均违反 JSON 语法却 parse 成功。'+' 分支本意是支持 +Infinity，副作用是放行一切前导 '+' 数字。
- 上游状态：master 同样未修。
- 修复思路：'+' 仅在 allowSpecialFloats 且匹配 Infinity 时放行；readNumber 要求整数部分至少一位数字，否则置 tokenError。

## 三、低优先级 / 观察项（确认存在但不建议本轮处理）

| # | 位置 | 问题 | 上游 |
|---|------|------|------|
| L1 | json_reader.cpp:390 / :1398 | 输入末尾的 `/*/` 被接受为完整注释（未终止注释漏报） | 未修 |
| L2 | json_writer.cpp:197-205 | utf8ToCodepoint 把游离续字节(0x80-0xBF)当双字节前导并 s+=1，吞掉后一个字符（输入本身非法 UTF-8，GIGO 性质） | 未修 |
| L3 | json_reader.cpp:215 / :1155 | dropped-null 占位符 offset 指向前一个逗号（offset 元数据偏差，仅影响 getOffsetStart/Limit 消费者） | 未修 |
| L4 | json_value.cpp:463-466 | copyPayload 先 release 后 dup，dup 抛异常（OOM）后 value_ 悬空 → 析构 double-free | 未修 |
| L5 | json_value.cpp:1153-1166 | insert(i, std::move(同数组元素)) 自别名时结果错误（C++11 构建） | 未修 |
| L6 | json_value.cpp:1399-1403 | Comments::has/get 无 set() 那样的边界检查，非法 CommentPlacement 越界读 | 未修 |
| L7 | json_value.cpp:280-284 | CZString 拷贝赋值浅拷贝（泄漏/双free隐患）；当前库内无调用路径（map 键为 const），属潜伏地雷 | 未修 |
| L8 | json_valueiterator.inl:48 | computeDistance 一侧 isNull_ 时迭代悬奇异 map 迭代器（UB，需用户混用无关迭代器） | 未修 |

## 四、排除的候选（误报及理由）

1. **decodeDouble 把 "1e-999"（整体下溢为 0）判为 "is not a number"** —— 上游 master 现行行为完全相同（`!isinf && fpclassify != FP_SUBNORMAL → 报错`），属上游有意决定，非缺陷。
2. **StreamWriterBuilder 的 dropNullPlaceholders 产生非法 JSON** —— writer.h 文档明确说明该选项故意输出非严格 JSON（喂给浏览器 JS），有意行为。
3. **fixNumericLocale 只处理 ',' 小数点** —— 现实 C locale 小数点只有 '.'/',' 两种，纯理论问题。
4. **BuiltStyledStreamWriter 跨 write() 复用时 childValues_ 残留致错** —— 验证后不可达：cs_==All 时 isMultilineArray 短路且 childValues_ 从未填充；cs_!=All 时 isMultilineArray 每次先 clear。同一 writer 的 cs_ 固定，两条路径不会交错。
5. **dist 缺 JSONCPP_CXX_STD_11 定义块（同步代理中断前的报告）** —— 定义块存在于 json.h:76-83 前言与 json-forwards.h，功能等价；哈希比对证实三份副本其余内容完全一致。

## 五、补充说明

- 手工回移的 decodeDouble 溢出处理（json_reader.cpp:613-627 / :1693-1707）经与 master 逐分支对照，语义等价（C++03 下用 value==0.0 / ==±DBL_MAX 判定替代 master 的 isinf/fpclassify），未发现回移引入的偏差。
- 回移的 `if (name.length() >= (1U << 30)) throwRuntimeError`（:1503）与 master 一致。
- 建议优先修复 #1、#2（上游已有现成修法，回移成本低、收益明确）；#3-#10 与 L1-L8 上游均未修，可按自身兼容性政策决定，修时需自行承担与上游分叉的维护成本。任何库代码改动请同步三份副本并跑三个 run_test*.bat。
- **处置更新（2026-07-31）：** #1、#2（高危，上游已修）已回移完成；#6（asInt64/asUInt64 边界 UB）、#7（Path::make release 野指针）经评估为"真 bug、改动局部、回归风险低"，已修复。#4 曾实现并验证，但因会令已弃用接口对非法输入更宽松、性价比不足而**撤回代码改动**（保留 characterization 测试 `ReaderTest/parseStreamWithFFByte` 盯防，详见二、4）。其余 #3、#5、#8、#9、#10 及 L1-L8 维持不修。当前三份副本单元测试 127/127 全绿。
