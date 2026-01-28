#include "mapparser.h"

#include <QFile>
#include <QRegularExpression>
#include <QTextStream>

namespace {
bool parseHex(const QString &text, quint64 &value)
{
    bool ok = false;
    value = text.toULongLong(&ok, 16);
    return ok;
}
} // namespace

bool MapParser::parse(const QString &filePath,
                      QVector<MemoryRegion> &regions,
                      QVector<SectionInfo> &sections,
                      quint64 &heapReserve,
                      quint64 &stackReserve,
                      QString &errorMessage)
{
    regions.clear();
    sections.clear();
    errorMessage.clear();
    heapReserve = 0;
    stackReserve = 0;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        errorMessage = QStringLiteral("无法打开文件: %1").arg(filePath);
        return false;
    }

    QTextStream in(&file);
    in.setCodec("UTF-8");

    bool inMemoryConfig = false;
    bool inSections = false;
    QRegularExpression memLine(R"(^\s*(\S+)\s+0x([0-9A-Fa-f]+)\s+0x([0-9A-Fa-f]+)\s*(\S+)?\s*$)");
    QRegularExpression heapLine(R"(^\s*0x[0-9A-Fa-f]+\s+_Min_Heap_Size\s*=\s*0x([0-9A-Fa-f]+))");
    QRegularExpression stackLine(R"(^\s*0x[0-9A-Fa-f]+\s+_Min_Stack_Size\s*=\s*0x([0-9A-Fa-f]+))");

    while (!in.atEnd()) {
        QString line = in.readLine();
        QString trimmed = line.trimmed();

        if (trimmed == QStringLiteral("Memory Configuration")) {
            inMemoryConfig = true;
            inSections = false;
            continue;
        }
        if (trimmed == QStringLiteral("Linker script and memory map")) {
            inSections = true;
            inMemoryConfig = false;
            continue;
        }

        if (inMemoryConfig) {
            if (trimmed.isEmpty() || trimmed.startsWith(QLatin1String("Name "))) {
                continue;
            }
            auto match = memLine.match(line);
            if (match.hasMatch()) {
                MemoryRegion region;
                region.name = match.captured(1);
                if (!parseHex(match.captured(2), region.origin) ||
                    !parseHex(match.captured(3), region.length)) {
                    continue;
                }
                region.attributes = match.captured(4);
                regions.append(region);
            } else if (!regions.isEmpty()) {
                // reached the end of the table
                inMemoryConfig = false;
            }
            continue;
        }

        if (!inSections) {
            continue;
        }

        if (!trimmed.startsWith('.')) {
            auto heapMatch = heapLine.match(trimmed);
            if (heapMatch.hasMatch()) {
                parseHex(heapMatch.captured(1), heapReserve);
                continue;
            }
            auto stackMatch = stackLine.match(trimmed);
            if (stackMatch.hasMatch()) {
                parseHex(stackMatch.captured(1), stackReserve);
                continue;
            }
            continue;
        }

        const QStringList tokens = trimmed.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (tokens.size() != 3) {
            continue; // likely a per-object contribution; we only keep top-level sizes
        }

        SectionInfo section;
        section.name = tokens.at(0);
        if (!parseHex(tokens.at(1), section.address) ||
            !parseHex(tokens.at(2), section.size)) {
            continue;
        }
        sections.append(section);
    }

    // Assign each section to its memory region by address
    for (auto &section : sections) {
        QString regionName = QStringLiteral("Unknown");
        for (const auto &region : regions) {
            if (section.address >= region.origin &&
                section.address < region.origin + region.length) {
                regionName = region.name;
                break;
            }
        }
        section.region = regionName;
    }

    if (sections.isEmpty()) {
        errorMessage = QStringLiteral("未在文件中找到输出区段，请确认文件是GNU ld生成的.map格式");
        return false;
    }

    return true;
}
