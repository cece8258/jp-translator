#ifndef PROPERNOUNDIALOG_H
#define PROPERNOUNDIALOG_H

#include <QDialog>
#include <QTableWidget>
#include <QPushButton>
#include <QComboBox>
#include <QLabel>
#include "propernounmanager.h"

/**
 * @brief 专有名词编辑对话框
 *
 * 功能：
 * - 表格显示所有专有名词（日文 / 中文 / 分类）
 * - 添加 / 编辑 / 删除条目
 * - 按分类筛选
 * - 导入 / 导出 CSV
 */
class ProperNounDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ProperNounDialog(ProperNounManager *manager, QWidget *parent = nullptr);

private slots:
    void onAddEntry();
    void onEditEntry();
    void onDeleteEntry();
    void onCategoryFilterChanged(const QString &category);
    void refreshTable();

private:
    void setupUi();

    ProperNounManager *m_manager;

    QTableWidget *m_table;
    QPushButton *m_addBtn;
    QPushButton *m_editBtn;
    QPushButton *m_deleteBtn;
    QComboBox *m_categoryFilter;
    QLabel *m_statsLabel;
};

#endif // PROPERNOUNDIALOG_H
