#include "propernoundialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QInputDialog>
#include <QDialogButtonBox>

ProperNounDialog::ProperNounDialog(ProperNounManager *manager, QWidget *parent)
    : QDialog(parent)
    , m_manager(manager)
{
    setWindowTitle(QStringLiteral("专有名词库管理"));
    setMinimumSize(700, 450);
    setupUi();
    refreshTable();

    connect(m_manager, &ProperNounManager::entriesChanged, this, &ProperNounDialog::refreshTable);
}

void ProperNounDialog::setupUi()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    // 顶部：筛选和统计
    QHBoxLayout *topLayout = new QHBoxLayout();
    topLayout->addWidget(new QLabel(QStringLiteral("分类筛选:"), this));

    m_categoryFilter = new QComboBox(this);
    m_categoryFilter->addItem(QStringLiteral("（全部）"));
    m_categoryFilter->setMinimumWidth(120);
    topLayout->addWidget(m_categoryFilter);

    topLayout->addStretch();

    m_statsLabel = new QLabel(this);
    topLayout->addWidget(m_statsLabel);

    mainLayout->addLayout(topLayout);

    // 表格
    m_table = new QTableWidget(0, 3, this);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("日文"),
        QStringLiteral("中文"),
        QStringLiteral("分类")
    });
    m_table->setAlternatingRowColors(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setColumnWidth(0, 200);
    m_table->setColumnWidth(1, 200);

    mainLayout->addWidget(m_table, 1);

    // 按钮行
    QHBoxLayout *btnLayout = new QHBoxLayout();

    m_addBtn = new QPushButton(QStringLiteral("＋ 添加"), this);
    m_editBtn = new QPushButton(QStringLiteral("✎ 编辑"), this);
    m_deleteBtn = new QPushButton(QStringLiteral("✕ 删除"), this);

    btnLayout->addWidget(m_addBtn);
    btnLayout->addWidget(m_editBtn);
    btnLayout->addWidget(m_deleteBtn);
    btnLayout->addStretch();

    // 标准对话框按钮
    QDialogButtonBox *buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok, this);
    btnLayout->addWidget(buttonBox);

    mainLayout->addLayout(btnLayout);

    // 连接
    connect(m_addBtn, &QPushButton::clicked, this, &ProperNounDialog::onAddEntry);
    connect(m_editBtn, &QPushButton::clicked, this, &ProperNounDialog::onEditEntry);
    connect(m_deleteBtn, &QPushButton::clicked, this, &ProperNounDialog::onDeleteEntry);
    connect(m_categoryFilter, &QComboBox::currentTextChanged,
            this, &ProperNounDialog::onCategoryFilterChanged);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
}

void ProperNounDialog::refreshTable()
{
    // 更新分类过滤器
    QString currentFilter = m_categoryFilter->currentText();
    m_categoryFilter->blockSignals(true);
    m_categoryFilter->clear();
    m_categoryFilter->addItem(QStringLiteral("（全部）"));
    QStringList cats = m_manager->categories();
    for (const QString &cat : cats) {
        m_categoryFilter->addItem(cat);
    }
    // 恢复之前的选中项
    int idx = m_categoryFilter->findText(currentFilter);
    if (idx >= 0) m_categoryFilter->setCurrentIndex(idx);
    m_categoryFilter->blockSignals(false);

    // 获取筛选后的条目
    QVector<ProperNounEntry> entries = m_manager->entries();
    QString filterCategory = m_categoryFilter->currentText();

    m_table->setRowCount(0);
    int shown = 0;

    for (const auto &entry : entries) {
        if (filterCategory != QStringLiteral("（全部）") && entry.category != filterCategory) {
            continue;
        }

        int row = m_table->rowCount();
        m_table->insertRow(row);
        m_table->setItem(row, 0, new QTableWidgetItem(entry.japanese));
        m_table->setItem(row, 1, new QTableWidgetItem(entry.chinese));
        m_table->setItem(row, 2, new QTableWidgetItem(entry.category));
        m_table->setRowHeight(row, 28);
        shown++;
    }

    m_statsLabel->setText(QStringLiteral("共 %1 条（显示 %2 条）")
                              .arg(entries.size()).arg(shown));
}

void ProperNounDialog::onCategoryFilterChanged(const QString &)
{
    refreshTable();
}

void ProperNounDialog::onAddEntry()
{
    // 简化版：使用输入对话框逐步获取
    bool ok;
    QString japanese = QInputDialog::getText(this,
        QStringLiteral("添加专有名词"),
        QStringLiteral("日文原文:"), QLineEdit::Normal, QString(), &ok);
    if (!ok || japanese.trimmed().isEmpty()) return;

    QString chinese = QInputDialog::getText(this,
        QStringLiteral("添加专有名词"),
        QStringLiteral("中文翻译:"), QLineEdit::Normal, QString(), &ok);
    if (!ok || chinese.trimmed().isEmpty()) return;

    QString category = QInputDialog::getText(this,
        QStringLiteral("添加专有名词"),
        QStringLiteral("分类（如：人名、地名、组织名）:"),
        QLineEdit::Normal, QStringLiteral("人名"), &ok);
    if (!ok) return;

    ProperNounEntry entry;
    entry.japanese = japanese.trimmed();
    entry.chinese = chinese.trimmed();
    entry.category = category.trimmed().isEmpty() ? QStringLiteral("未分类") : category.trimmed();

    m_manager->addEntry(entry);
}

void ProperNounDialog::onEditEntry()
{
    int row = m_table->currentRow();
    if (row < 0) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先选择要编辑的条目。"));
        return;
    }

    // 获取原始条目在完整列表中的索引
    QVector<ProperNounEntry> entries = m_manager->entries();
    QString jp = m_table->item(row, 0)->text();
    QString cn = m_table->item(row, 1)->text();

    int realIndex = -1;
    for (int i = 0; i < entries.size(); ++i) {
        if (entries[i].japanese == jp && entries[i].chinese == cn) {
            realIndex = i;
            break;
        }
    }
    if (realIndex < 0) return;

    bool ok;
    QString newJapanese = QInputDialog::getText(this,
        QStringLiteral("编辑专有名词"),
        QStringLiteral("日文原文:"), QLineEdit::Normal, jp, &ok);
    if (!ok || newJapanese.trimmed().isEmpty()) return;

    QString newChinese = QInputDialog::getText(this,
        QStringLiteral("编辑专有名词"),
        QStringLiteral("中文翻译:"), QLineEdit::Normal, cn, &ok);
    if (!ok || newChinese.trimmed().isEmpty()) return;

    QString newCategory = QInputDialog::getText(this,
        QStringLiteral("编辑专有名词"),
        QStringLiteral("分类:"), QLineEdit::Normal,
        m_table->item(row, 2)->text(), &ok);
    if (!ok) return;

    ProperNounEntry entry;
    entry.japanese = newJapanese.trimmed();
    entry.chinese = newChinese.trimmed();
    entry.category = newCategory.trimmed().isEmpty() ? QStringLiteral("未分类") : newCategory.trimmed();

    m_manager->updateEntry(realIndex, entry);
}

void ProperNounDialog::onDeleteEntry()
{
    int row = m_table->currentRow();
    if (row < 0) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先选择要删除的条目。"));
        return;
    }

    auto reply = QMessageBox::question(this,
        QStringLiteral("确认删除"),
        QStringLiteral("确定要删除专有名词 \"%1 → %2\" 吗？")
            .arg(m_table->item(row, 0)->text(), m_table->item(row, 1)->text()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);

    if (reply != QMessageBox::Yes) return;

    // 找到在完整列表中的索引
    QVector<ProperNounEntry> entries = m_manager->entries();
    QString jp = m_table->item(row, 0)->text();
    QString cn = m_table->item(row, 1)->text();

    for (int i = 0; i < entries.size(); ++i) {
        if (entries[i].japanese == jp && entries[i].chinese == cn) {
            m_manager->removeEntry(i);
            break;
        }
    }
}
