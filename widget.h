#ifndef WIDGET_H
#define WIDGET_H

#include "mapparser.h"
#include <QWidget>
#include <QVector>

class QLayout;

QT_BEGIN_NAMESPACE
namespace Ui {
class Widget;
}
QT_END_NAMESPACE

class Widget : public QWidget
{
    Q_OBJECT

public:
    explicit Widget(QWidget *parent = nullptr);
    ~Widget();

private:
    void connectSignals();
    void loadMapFile(const QString &filePath);
    void refreshMemoryPanel();
    void refreshSectionTable();
    void refreshChart();
    void refreshRegionPie();
    void refreshRamPie();
    void clearLayout(QLayout *layout);
    QString humanReadableBytes(quint64 bytes, bool withUnit = true) const;
    quint64 usedBytesForRegion(const QString &regionName, bool includeReserved = false) const;
    quint64 ramReservedBytes() const;
    QVector<SectionInfo> filteredSections() const;
    void updateRegionFilter();
    void setStatus(const QString &text, bool isError = false);

    Ui::Widget *ui = nullptr;
    QString currentFilePath;
    QVector<MemoryRegion> memoryRegions;
    QVector<SectionInfo> sections;
    quint64 heapReserveBytes = 0;
    quint64 stackReserveBytes = 0;
};

#endif // WIDGET_H
