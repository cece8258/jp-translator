#include <QApplication>
#include <QStyleFactory>
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("JP Translator");
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("JPTranslator");

    // 使用Fusion风格，跨平台一致外观
    app.setStyle(QStyleFactory::create("Fusion"));

    // 全局样式表
    app.setStyleSheet(R"(
        QMainWindow {
            background-color: #f5f5f5;
        }
        QGroupBox {
            font-weight: bold;
            border: 1px solid #ddd;
            border-radius: 6px;
            margin-top: 10px;
            padding-top: 16px;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 12px;
            padding: 0 6px;
        }
        QPushButton {
            padding: 6px 18px;
            border-radius: 4px;
            border: 1px solid #c0c0c0;
            background-color: #ffffff;
            min-height: 28px;
        }
        QPushButton:hover {
            background-color: #e8f0fe;
            border-color: #4a90d9;
        }
        QPushButton:pressed {
            background-color: #d0e0f8;
        }
        QPushButton#startBtn {
            background-color: #4a90d9;
            color: white;
            border: none;
            font-weight: bold;
            padding: 8px 32px;
            font-size: 14px;
        }
        QPushButton#startBtn:hover {
            background-color: #357abd;
        }
        QPushButton#startBtn:disabled {
            background-color: #b0b0b0;
        }
        QTableWidget {
            gridline-color: #e0e0e0;
            selection-background-color: #e8f0fe;
            alternate-background-color: #fafafa;
        }
        QTableWidget::item {
            padding: 4px 8px;
        }
        QHeaderView::section {
            background-color: #f0f0f0;
            padding: 6px;
            border: 1px solid #ddd;
            font-weight: bold;
        }
        QProgressBar {
            border: 1px solid #ddd;
            border-radius: 4px;
            text-align: center;
            height: 22px;
        }
        QProgressBar::chunk {
            background-color: #4a90d9;
            border-radius: 3px;
        }
        QLineEdit, QTextEdit {
            border: 1px solid #c0c0c0;
            border-radius: 4px;
            padding: 4px 8px;
        }
        QLineEdit:focus, QTextEdit:focus {
            border-color: #4a90d9;
        }
    )");

    MainWindow window;
    window.resize(1100, 750);
    window.show();

    return app.exec();
}
