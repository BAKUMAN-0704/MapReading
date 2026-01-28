#include "widget.h"
#include "./ui_widget.h"

#include <QtCharts/QBarCategoryAxis>
#include <QtCharts/QBarSeries>
#include <QtCharts/QBarSet>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QValueAxis>
#include <QtCharts/QPieSeries>
#include <QtCharts/QPieSlice>

#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLayoutItem>
#include <QProgressBar>
#include <QSet>
#include <algorithm>
#include <limits>

Widget::Widget(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::Widget)
{
    ui->setupUi(this);

    ui->sectionTable->horizontalHeader()->setStretchLastSection(true);
    ui->sectionTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    ui->sectionTable->verticalHeader()->setVisible(false);
    ui->sectionTable->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->sectionTable->setSortingEnabled(true);

    connectSignals();

    // Try to auto-load a map file in the working directory
    const QString defaultPath = QDir::current().filePath(QStringLiteral("MatrixKeyboard.map"));
    if (QFile::exists(defaultPath)) {
        ui->lineEditPath->setText(defaultPath);
        loadMapFile(defaultPath);
    } else {
        setStatus(QStringLiteral("在当前目录未找到 MatrixKeyboard.map，请手动选择 .map 文件"));
    }
}

Widget::~Widget()
{
    delete ui;
}

void Widget::connectSignals()
{
    connect(ui->btnBrowse, &QPushButton::clicked, this, [this]() {
        const QString startDir = QFileInfo(ui->lineEditPath->text()).absolutePath();
        const QString filePath = QFileDialog::getOpenFileName(
            this, tr("选择 .map 文件"), startDir, tr("Map Files (*.map);;All Files (*.*)"));
        if (!filePath.isEmpty()) {
            loadMapFile(filePath);
        }
    });

    connect(ui->btnReload, &QPushButton::clicked, this, [this]() {
        if (!ui->lineEditPath->text().isEmpty()) {
            loadMapFile(ui->lineEditPath->text());
        }
    });

    connect(ui->comboRegion, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) {
                refreshSectionTable();
                refreshChart();
                refreshRegionPie();
                refreshRamPie();
            });
}

void Widget::loadMapFile(const QString &filePath)
{
    QString errorMessage;
    if (!MapParser::parse(filePath, memoryRegions, sections, heapReserveBytes, stackReserveBytes,
                         errorMessage)) {
        setStatus(errorMessage.isEmpty() ? tr("解析失败") : errorMessage, true);
        ui->lineEditPath->setText(filePath);
        updateRegionFilter();
        refreshMemoryPanel();
        refreshSectionTable();
        refreshChart();
        refreshRegionPie();
        refreshRamPie();
        return;
    }

    currentFilePath = filePath;
    ui->lineEditPath->setText(filePath);
    updateRegionFilter();
    refreshMemoryPanel();
    refreshSectionTable();
    refreshChart();
    refreshRegionPie();
    refreshRamPie();

    QFileInfo info(filePath);
    setStatus(QStringLiteral("已加载 %1 (%2 字节)")
                  .arg(info.fileName())
                  .arg(info.size()));
}

void Widget::refreshMemoryPanel()
{
    clearLayout(ui->memoryUsageLayout);

    if (memoryRegions.isEmpty()) {
        ui->memorySummaryLabel->setText(tr("未找到 Memory Configuration 段落"));
        ui->memoryUsageLayout->addStretch();
        return;
    }

    QStringList lines;
    for (const auto &region : memoryRegions) {
        quint64 used = usedBytesForRegion(region.name);
        if (region.name.compare(QStringLiteral("RAM"), Qt::CaseInsensitive) == 0) {
            used += ramReservedBytes();
        }

        const double percent =
            region.length == 0 ? 0.0
                               : (static_cast<double>(used) / static_cast<double>(region.length)) *
                                     100.0;

        auto *row = new QWidget(this);
        auto *layout = new QHBoxLayout(row);
        layout->setContentsMargins(0, 0, 0, 0);

        auto *nameLabel = new QLabel(
            QStringLiteral("%1  (起点 0x%2, 容量 %3)")
                .arg(region.name)
                .arg(region.origin, 0, 16)
                .arg(humanReadableBytes(region.length)),
            row);
        nameLabel->setMinimumWidth(220);

        auto *bar = new QProgressBar(row);
        const int maxValue =
            region.length > static_cast<quint64>(std::numeric_limits<int>::max())
                ? std::numeric_limits<int>::max()
                : static_cast<int>(region.length);
        const int value =
            used > static_cast<quint64>(maxValue) ? maxValue : static_cast<int>(used);
        bar->setRange(0, std::max(1, maxValue));
        bar->setValue(value);
        bar->setFormat(QStringLiteral("%1 / %2 (%3%)")
                           .arg(humanReadableBytes(used))
                           .arg(humanReadableBytes(region.length))
                           .arg(QString::number(percent, 'f', 1)));

        auto *detail = new QLabel(
            QStringLiteral("已用 %1，剩余 %2")
                .arg(humanReadableBytes(used))
                .arg(humanReadableBytes(region.length > used ? region.length - used : 0)),
            row);
        detail->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

        layout->addWidget(nameLabel, 1);
        layout->addWidget(bar, 3);
        layout->addWidget(detail, 1);

        ui->memoryUsageLayout->addWidget(row);

        lines << QStringLiteral("%1: 使用 %2 / %3 (%4%)")
                     .arg(region.name)
                     .arg(humanReadableBytes(used))
                     .arg(humanReadableBytes(region.length))
                     .arg(QString::number(percent, 'f', 1));
    }

    if (heapReserveBytes > 0 || stackReserveBytes > 0) {
        lines << QStringLiteral("RAM 预留: Heap %1, Stack %2")
                     .arg(humanReadableBytes(heapReserveBytes))
                     .arg(humanReadableBytes(stackReserveBytes));
    }

    ui->memorySummaryLabel->setText(lines.join(QStringLiteral("\n")));
    ui->memoryUsageLayout->addStretch();
}

void Widget::refreshSectionTable()
{
    const auto filtered = filteredSections();
    ui->sectionTable->setRowCount(filtered.size());

    for (int row = 0; row < filtered.size(); ++row) {
        const auto &sec = filtered.at(row);

        auto *nameItem = new QTableWidgetItem(sec.name);
        auto *addrItem = new QTableWidgetItem;
        addrItem->setData(Qt::DisplayRole, QStringLiteral("0x%1").arg(sec.address, 0, 16)
                                                       .toUpper());
        auto *sizeItem = new QTableWidgetItem;
        sizeItem->setData(Qt::DisplayRole, static_cast<qulonglong>(sec.size));

        auto *sizeKbItem = new QTableWidgetItem;
        sizeKbItem->setData(Qt::DisplayRole, static_cast<double>(sec.size) / 1024.0);
        sizeKbItem->setText(QString::number(static_cast<double>(sec.size) / 1024.0, 'f', 2));

        auto *regionItem = new QTableWidgetItem(sec.region);

        ui->sectionTable->setItem(row, 0, nameItem);
        ui->sectionTable->setItem(row, 1, addrItem);
        ui->sectionTable->setItem(row, 2, sizeItem);
        ui->sectionTable->setItem(row, 3, sizeKbItem);
        ui->sectionTable->setItem(row, 4, regionItem);
    }

    ui->sectionTable->setSortingEnabled(true);
    ui->sectionTable->sortItems(2, Qt::DescendingOrder);
}

void Widget::refreshChart()
{
    const auto filtered = filteredSections();
    QVector<SectionInfo> top = filtered;
    std::sort(top.begin(), top.end(), [](const SectionInfo &a, const SectionInfo &b) {
        return a.size > b.size;
    });
    if (top.size() > 10) {
        top.resize(10);
    }

    auto *chart = new QtCharts::QChart();
    chart->legend()->setVisible(false);

    if (top.isEmpty()) {
        chart->setTitle(tr("没有可展示的数据"));
        ui->chartView->setChart(chart);
        return;
    }

    auto *series = new QtCharts::QBarSeries(chart);
    auto *set = new QtCharts::QBarSet(tr("字节"), series);
    QStringList categories;

    for (const auto &sec : top) {
        *set << static_cast<qreal>(sec.size);
        QString name = sec.name;
        if (name.size() > 18) {
            name = name.left(15) + QStringLiteral("...");
        }
        categories << name;
    }

    series->append(set);
    chart->addSeries(series);
    chart->setTitle(tr("区段大小 Top10"));

    auto *axisX = new QtCharts::QBarCategoryAxis(chart);
    axisX->append(categories);
    axisX->setLabelsAngle(-35);
    chart->addAxis(axisX, Qt::AlignBottom);
    series->attachAxis(axisX);

    auto *axisY = new QtCharts::QValueAxis(chart);
    axisY->setTitleText(tr("字节"));
    axisY->setLabelFormat("%i");
    chart->addAxis(axisY, Qt::AlignLeft);
    series->attachAxis(axisY);

    ui->chartView->setChart(chart);
}

void Widget::refreshRegionPie()
{
    auto *chart = new QtCharts::QChart();
    chart->legend()->setVisible(true);
    chart->setTitle(tr("各内存区域已用占比"));

    quint64 totalUsed = 0;
    for (const auto &region : memoryRegions) {
        quint64 used = usedBytesForRegion(region.name);
        if (region.name.compare(QStringLiteral("RAM"), Qt::CaseInsensitive) == 0) {
            used += ramReservedBytes();
        }
        totalUsed += used;
    }

    if (memoryRegions.isEmpty() || totalUsed == 0) {
        chart->setTitle(tr("没有可展示的数据"));
        ui->chartViewRegionPie->setChart(chart);
        return;
    }

    auto *series = new QtCharts::QPieSeries(chart);
    for (const auto &region : memoryRegions) {
        quint64 used = usedBytesForRegion(region.name);
        if (region.name.compare(QStringLiteral("RAM"), Qt::CaseInsensitive) == 0) {
            used += ramReservedBytes();
        }
        if (used == 0)
            continue;
        auto slice = series->append(
            QStringLiteral("%1 (%2)").arg(region.name, humanReadableBytes(used)), used);
        slice->setLabelVisible(true);
    }

    chart->addSeries(series);
    ui->chartViewRegionPie->setChart(chart);
}

void Widget::refreshRamPie()
{
    auto *chart = new QtCharts::QChart();
    chart->legend()->setVisible(true);
    chart->setTitle(tr("RAM 内部占用"));

    auto ramIt = std::find_if(memoryRegions.begin(), memoryRegions.end(),
                              [](const MemoryRegion &r) {
                                  return r.name.compare(QStringLiteral("RAM"),
                                                        Qt::CaseInsensitive) == 0;
                              });
    if (ramIt == memoryRegions.end()) {
        chart->setTitle(tr("未找到 RAM 区域"));
        ui->chartViewRamPie->setChart(chart);
        return;
    }

    const quint64 ramTotal = ramIt->length;
    const quint64 ramSections = usedBytesForRegion(ramIt->name);
    const quint64 ramReserve = ramReservedBytes();
    const quint64 ramFree =
        ramTotal > (ramSections + ramReserve) ? (ramTotal - ramSections - ramReserve) : 0;

    auto *series = new QtCharts::QPieSeries(chart);
    series->setHoleSize(0.35);

    if (ramSections > 0) {
        auto slice = series->append(tr("已分配段 %1").arg(humanReadableBytes(ramSections)),
                                    ramSections);
        slice->setLabelVisible(true);
    }
    if (heapReserveBytes > 0) {
        auto slice =
            series->append(tr("Heap 预留 %1").arg(humanReadableBytes(heapReserveBytes)),
                           heapReserveBytes);
        slice->setLabelVisible(true);
    }
    if (stackReserveBytes > 0) {
        auto slice =
            series->append(tr("Stack 预留 %1").arg(humanReadableBytes(stackReserveBytes)),
                           stackReserveBytes);
        slice->setLabelVisible(true);
    }
    if (ramFree > 0) {
        auto slice =
            series->append(tr("剩余 %1").arg(humanReadableBytes(ramFree)), ramFree);
        slice->setLabelVisible(true);
    }

    if (series->isEmpty()) {
        chart->setTitle(tr("RAM 没有可展示的数据"));
    } else {
        chart->addSeries(series);
    }
    ui->chartViewRamPie->setChart(chart);
}

void Widget::updateRegionFilter()
{
    const QString previous = ui->comboRegion->currentData().toString();

    ui->comboRegion->blockSignals(true);
    ui->comboRegion->clear();
    ui->comboRegion->addItem(QStringLiteral("全部"), QVariant());

    QSet<QString> seen;
    for (const auto &region : memoryRegions) {
        if (seen.contains(region.name))
            continue;
        ui->comboRegion->addItem(region.name, region.name);
        seen.insert(region.name);
    }

    bool hasUnknown = false;
    for (const auto &sec : sections) {
        if (sec.region == QStringLiteral("Unknown")) {
            hasUnknown = true;
            break;
        }
    }
    if (hasUnknown) {
        ui->comboRegion->addItem(QStringLiteral("Unknown"), QStringLiteral("Unknown"));
    }

    const int index = ui->comboRegion->findData(previous);
    if (index >= 0) {
        ui->comboRegion->setCurrentIndex(index);
    }
    ui->comboRegion->blockSignals(false);
}

void Widget::clearLayout(QLayout *layout)
{
    if (!layout) {
        return;
    }
    QLayoutItem *child;
    while ((child = layout->takeAt(0)) != nullptr) {
        if (child->widget()) {
            child->widget()->deleteLater();
        }
        if (child->layout()) {
            clearLayout(child->layout());
        }
        delete child;
    }
}

QString Widget::humanReadableBytes(quint64 bytes, bool withUnit) const
{
    static const char *units[] = {"B", "KiB", "MiB", "GiB"};
    double value = static_cast<double>(bytes);
    int unit = 0;
    while (value >= 1024.0 && unit < 3) {
        value /= 1024.0;
        ++unit;
    }
    QString number = QString::number(value, value < 10.0 ? 'f' : 'f', value < 10.0 ? 2 : 1);
    return withUnit ? QStringLiteral("%1 %2").arg(number).arg(units[unit]) : number;
}

quint64 Widget::usedBytesForRegion(const QString &regionName, bool includeReserved) const
{
    quint64 sum = 0;
    for (const auto &sec : sections) {
        if (regionName.isEmpty() || sec.region == regionName) {
            sum += sec.size;
        }
    }
    if (includeReserved && regionName.compare(QStringLiteral("RAM"), Qt::CaseInsensitive) == 0) {
        sum += ramReservedBytes();
    }
    return sum;
}

quint64 Widget::ramReservedBytes() const
{
    return heapReserveBytes + stackReserveBytes;
}

QVector<SectionInfo> Widget::filteredSections() const
{
    const QString filter = ui->comboRegion->currentData().toString();
    if (filter.isEmpty()) {
        return sections;
    }

    QVector<SectionInfo> filtered;
    filtered.reserve(sections.size());
    for (const auto &sec : sections) {
        if (sec.region == filter) {
            filtered.push_back(sec);
        }
    }
    return filtered;
}

void Widget::setStatus(const QString &text, bool isError)
{
    ui->statusLabel->setStyleSheet(isError ? QStringLiteral("color: crimson;")
                                           : QString());
    ui->statusLabel->setText(text);
}
