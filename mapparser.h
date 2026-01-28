// Simple parser for GNU ld .map files produced by embedded toolchains
// Extracts memory regions and top-level output section sizes.
#ifndef MAPPARSER_H
#define MAPPARSER_H

#include <QString>
#include <QVector>

struct MemoryRegion
{
    QString name;
    quint64 origin = 0;
    quint64 length = 0;
    QString attributes;
};

struct SectionInfo
{
    QString name;
    quint64 address = 0;
    quint64 size = 0;
    QString region; // Filled after matching address to a memory region
};

class MapParser
{
public:
    static bool parse(const QString &filePath,
                      QVector<MemoryRegion> &regions,
                      QVector<SectionInfo> &sections,
                      quint64 &heapReserve,
                      quint64 &stackReserve,
                      QString &errorMessage);
};

#endif // MAPPARSER_H
