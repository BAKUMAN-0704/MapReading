# MapReading - 内存映射文件分析工具

## 项目简介

MapReading 是一个基于 Qt 开发的桌面应用程序，用于解析和可视化 GNU 链接器（ld）生成的 `.map` 文件。该工具主要用于嵌入式开发、固件分析和内存优化，帮助开发者快速了解程序的内存布局、各部分的大小分布及堆栈使用情况。

## 功能特性

### 核心功能
- **Map 文件解析**：支持 GNU ld 工具链生成的 `.map` 文件解析
- **内存区域显示**：列出并展示所有定义的内存区域（如 FLASH、RAM 等）及其地址空间
- **Section 信息表**：显示详细的代码段信息，包括地址、大小和所属内存区域
- **堆栈信息**：提取并显示 `_Min_Heap_Size` 和 `_Min_Stack_Size`

### 数据可视化
- **内存区域柱状图**：展示各内存区域的使用情况
- **区域占用饼图**：直观显示各个代码段在内存中的占用比例
- **RAM 使用饼图**：展示 RAM 中堆、栈和其他数据的分布

### 用户交互
- **文件加载**：支持通过文件对话框选择 `.map` 文件
- **Section 筛选**：通过下拉菜单筛选特定内存区域的 sections
- **实时刷新**：修改筛选条件时自动更新所有图表和数据显示
- **友好的界面**：显示文件路径、解析状态和错误提示

## 项目结构

```
MapReading/
├── CMakeLists.txt           # CMake 构建配置文件
├── main.cpp                 # 应用程序入口
├── widget.h / widget.cpp    # 主窗口类（UI 逻辑和数据处理）
├── widget.ui                # Qt Designer UI 设计文件
├── mapparser.h / mapparser.cpp  # Map 文件解析器
├── README.md                # 项目说明文档
└── build/                   # 构建输出目录
```

## 技术栈

- **语言**：C++17
- **框架**：Qt 5.15 / Qt 6+
- **构建系统**：CMake 3.16+
- **依赖**：Qt Widgets、Qt Charts

## 构建与编译

### 系统要求
- Windows / Linux / macOS
- Qt 5.15 或更高版本
- CMake 3.16 或更高版本
- 支持 C++17 的 C++ 编译器

### 编译步骤

```bash
# 创建构建目录
mkdir build && cd build

# 运行 CMake
cmake ..

# 编译项目
cmake --build .

# 运行应用
./MapReading
```

## 使用指南

### 基本使用流程
1. 启动应用程序
2. 点击"选择文件"按钮或直接选择一个 `.map` 文件
3. 应用会自动解析文件并显示内存布局信息
4. 在"筛选 Section"下拉菜单中选择特定内存区域来查看该区域的详细信息
5. 查看各种图表了解内存分布情况

### 输入文件格式
应用支持 GNU 链接器脚本生成的 `.map` 文件格式，通常包含以下部分：
- **Memory Configuration**：定义的内存区域（地址、大小）
- **Linker script and memory map**：实际的代码段分配情况
- **Heap 和 Stack 大小**：系统配置的堆栈大小

## 代码架构

### 主要类设计

#### MapParser（mapparser.h/cpp）
- 静态方法 `parse()`：处理 .map 文件解析
- 使用正则表达式提取内存区域和代码段信息
- 返回提取的结构化数据和错误消息

#### Widget（widget.h/cpp）
- 继承自 `QWidget`，作为应用主窗口
- 负责 UI 初始化、用户交互处理
- 实现数据的可视化和图表刷新
- 管理应用状态和缓存的内存信息

### 核心数据结构
```cpp
struct MemoryRegion {
    QString name;           // 区域名称
    quint64 origin;         // 起始地址
    quint64 length;         // 长度
    QString attributes;     // 属性
};

struct SectionInfo {
    QString name;           // Section 名称
    quint64 address;        // 地址
    quint64 size;           // 大小
    QString region;         // 所属内存区域
};
```

## 主要特性实现

### 内存区域识别
- 解析"Memory Configuration"段落，提取所有定义的内存区域
- 通过地址匹配将 sections 关联到对应的内存区域

### 堆栈检测
- 通过正则表达式识别 `_Min_Heap_Size` 和 `_Min_Stack_Size` 符号
- 提取预留的堆栈大小用于容量规划

### 数据可视化
- 使用 Qt Charts 库创建柱状图和饼图
- 自动计算内存占用百分比
- 使用人类可读的字节单位（B、KB、MB、GB）

## 文件示例

### .map 文件示例片段
```
Memory Configuration

Name             Origin             Length             Attributes
flash            0x00000000         0x00080000         xr
ram              0x20000000         0x00020000         rw
...

Linker script and memory map

.text           0x00000000       0x0001f234
 *(.text*)
  0x00000000        0x100 ./objects/startup.o
  0x00000100       0x2f34 ./objects/main.o
...
```

## 扩展与改进建议

1. **支持更多 Map 格式**：扩展解析器支持其他编译工具链生成的格式
2. **导出功能**：支持将分析结果导出为 CSV、JSON 或图表
3. **对比分析**：支持加载多个 .map 文件进行对比分析
4. **搜索功能**：为 Section 列表添加搜索过滤
5. **性能优化**：支持大型 .map 文件的增量加载和处理
6. **跨平台改进**：优化在 Linux 和 macOS 上的界面适配

## 许可证

本项目遵循开源许可证。

## 贡献指南

欢迎提交 Issue 和 Pull Request 来改进本项目！

---

**最后更新**：2026年1月
