#include "mainwindow.h"
#include "propernoundialog.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QMessageBox>
#include <QHeaderView>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QFileInfo>
#include <QDir>
#include <QDateTime>
#include <QApplication>
#include <QStatusBar>
#include <QMenu>
#include <QAction>

// ============================================================================
// 构造与析构
// ============================================================================

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_apiKeyManager(new ApiKeyManager(this))
    , m_preprocessor(new JsonPreprocessor(this))
    , m_engine(new TranslationEngine(this))
    , m_translationMemory(new TranslationMemory(this))
    , m_properNounManager(new ProperNounManager(this))
    , m_modeManager(new TranslationModeManager(this))
{
    setWindowTitle(QStringLiteral("日语翻译工具 - DeepSeek API"));
    initManagers();
    setupUi();
    setupMenuBar();
    setupConnections();
    loadApiKeyOnStartup();
    updateControlStates();
    updateMemoryStats();
    logMessage(QStringLiteral("程序启动完成。翻译记忆库: %1条 | 翻译模式: %2")
                   .arg(m_translationMemory->totalEntries())
                   .arg(m_modeManager->currentMode().name));
}

MainWindow::~MainWindow() = default;

void MainWindow::initManagers()
{
    // 加载翻译模式（首次运行自动创建默认文件）
    m_modeManager->load();

    // 加载翻译记忆库
    m_translationMemory->load();

    // 加载专有名词库
    m_properNounManager->load();

    // 注入到引擎
    m_engine->setTranslationMemory(m_translationMemory);
    m_engine->setProperNounManager(m_properNounManager);

    // 设置默认模式和提示词
    TranslationMode mode = m_modeManager->currentMode();
    m_engine->setModeId(mode.id);
    m_engine->setSystemPrompt(mode.systemPrompt);
}

// ============================================================================
// UI构建
// ============================================================================

void MainWindow::setupUi()
{
    QWidget *centralWidget = new QWidget(this);
    setCentralWidget(centralWidget);

    QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->setSpacing(8);
    mainLayout->setContentsMargins(16, 10, 16, 10);

    // -------- 1. API密钥配置区 --------
    m_apiGroupBox = new QGroupBox(QStringLiteral("🔑 DeepSeek API 密钥配置"), this);
    QHBoxLayout *apiLayout = new QHBoxLayout(m_apiGroupBox);

    m_apiKeyEdit = new QLineEdit(this);
    m_apiKeyEdit->setPlaceholderText(QStringLiteral("请输入DeepSeek API密钥（以sk-开头）..."));
    m_apiKeyEdit->setEchoMode(QLineEdit::Password);
    m_apiKeyEdit->setMinimumWidth(360);

    m_saveApiKeyBtn = new QPushButton(QStringLiteral("💾 保存密钥"), this);
    m_clearApiKeyBtn = new QPushButton(QStringLiteral("🗑 清除"), this);
    m_apiStatusLabel = new QLabel(this);
    m_apiStatusLabel->setStyleSheet("color: #888;");

    apiLayout->addWidget(new QLabel(QStringLiteral("API密钥:"), this));
    apiLayout->addWidget(m_apiKeyEdit, 1);
    apiLayout->addWidget(m_saveApiKeyBtn);
    apiLayout->addWidget(m_clearApiKeyBtn);
    apiLayout->addWidget(m_apiStatusLabel);

    mainLayout->addWidget(m_apiGroupBox);

    // -------- 2. 文件选择区 --------
    m_fileGroupBox = new QGroupBox(QStringLiteral("📁 翻译文件"), this);
    QHBoxLayout *fileLayout = new QHBoxLayout(m_fileGroupBox);

    m_filePathEdit = new QLineEdit(this);
    m_filePathEdit->setPlaceholderText(QStringLiteral("选择需要翻译的JSON文件..."));
    m_filePathEdit->setReadOnly(true);

    m_browseFileBtn = new QPushButton(QStringLiteral("📂 选择文件"), this);
    m_validateFileBtn = new QPushButton(QStringLiteral("✅ 验证格式"), this);
    m_fileInfoLabel = new QLabel(this);

    m_retryModeCheckBox = new QCheckBox(QStringLiteral("🔄 仅翻译失败条目（假名检测）"), this);
    m_retryModeCheckBox->setToolTip(
        QStringLiteral("仅翻译包含平假名/片假名的条目。已翻译的中文不含假名，不会被重复翻译。"));
    m_retryModeCheckBox->setEnabled(false);

    // 专有名词按钮
    m_properNounBtn = new QPushButton(QStringLiteral("📚 专有名词库"), this);
    m_properNounBtn->setToolTip(QStringLiteral("管理专有名词（人名/地名等），防止错翻"));

    // 记忆库统计
    m_memoryStatsLabel = new QLabel(this);
    m_memoryStatsLabel->setStyleSheet("color: #666; font-size: 11px;");

    fileLayout->addWidget(new QLabel(QStringLiteral("文件:"), this));
    fileLayout->addWidget(m_filePathEdit, 1);
    fileLayout->addWidget(m_browseFileBtn);
    fileLayout->addWidget(m_validateFileBtn);
    fileLayout->addWidget(m_fileInfoLabel);
    fileLayout->addWidget(m_retryModeCheckBox);
    fileLayout->addWidget(m_properNounBtn);
    fileLayout->addWidget(m_memoryStatsLabel);

    mainLayout->addWidget(m_fileGroupBox);

    // -------- 3. 翻译控制区 --------
    m_controlGroupBox = new QGroupBox(QStringLiteral("⚙️ 翻译控制"), this);
    QHBoxLayout *controlLayout = new QHBoxLayout(m_controlGroupBox);

    m_startBtn = new QPushButton(QStringLiteral("🚀 开始翻译"), this);
    m_startBtn->setObjectName("startBtn");
    m_startBtn->setMinimumHeight(36);

    m_pauseResumeBtn = new QPushButton(QStringLiteral("⏸ 暂停"), this);
    m_pauseResumeBtn->setEnabled(false);
    m_pauseResumeBtn->setMinimumHeight(36);

    m_cancelBtn = new QPushButton(QStringLiteral("⏹ 取消"), this);
    m_cancelBtn->setEnabled(false);
    m_cancelBtn->setMinimumHeight(36);

    m_saveBtn = new QPushButton(QStringLiteral("💾 保存翻译结果"), this);
    m_saveBtn->setEnabled(false);
    m_saveBtn->setMinimumHeight(36);
    m_saveBtn->setStyleSheet(
        "QPushButton { background-color: #27ae60; color: white; border: none; "
        "font-weight: bold; padding: 8px 20px; }"
        "QPushButton:hover { background-color: #219a52; }"
        "QPushButton:disabled { background-color: #b0b0b0; }");

    // 翻译模式选择
    QLabel *modeLabelTitle = new QLabel(QStringLiteral("翻译模式:"), this);
    m_modeComboBox = new QComboBox(this);
    m_modeComboBox->setMinimumWidth(120);
    m_modeComboBox->setToolTip(QStringLiteral("选择翻译模式以匹配不同类型的文本"));

    m_progressBar = new QProgressBar(this);
    m_progressBar->setMinimum(0);
    m_progressBar->setMaximum(100);
    m_progressBar->setValue(0);
    m_progressBar->setMinimumWidth(150);

    m_progressLabel = new QLabel(QStringLiteral("就绪"), this);
    m_batchLabel = new QLabel(this);

    QLabel *concurrencyLabel = new QLabel(QStringLiteral("并发:"), this);
    m_concurrencySpinBox = new QSpinBox(this);
    m_concurrencySpinBox->setRange(1, 5);
    m_concurrencySpinBox->setValue(2);
    m_concurrencySpinBox->setToolTip(QStringLiteral("同时发送的API请求数(1-5)"));
    m_concurrencySpinBox->setFixedWidth(50);

    controlLayout->addWidget(m_startBtn);
    controlLayout->addWidget(m_pauseResumeBtn);
    controlLayout->addWidget(m_cancelBtn);
    controlLayout->addWidget(m_saveBtn);
    controlLayout->addStretch();
    controlLayout->addWidget(modeLabelTitle);
    controlLayout->addWidget(m_modeComboBox);
    controlLayout->addSpacing(8);
    controlLayout->addWidget(concurrencyLabel);
    controlLayout->addWidget(m_concurrencySpinBox);
    controlLayout->addSpacing(12);
    controlLayout->addWidget(m_batchLabel);
    controlLayout->addWidget(m_progressBar);
    controlLayout->addWidget(m_progressLabel);

    mainLayout->addWidget(m_controlGroupBox);

    // -------- 4. 翻译结果表格 --------
    m_resultGroupBox = new QGroupBox(QStringLiteral("📝 翻译结果（实时显示）"), this);
    QVBoxLayout *resultLayout = new QVBoxLayout(m_resultGroupBox);

    m_resultTable = new QTableWidget(0, 4, this);
    m_resultTable->setHorizontalHeaderLabels({
        QStringLiteral("序号"), QStringLiteral("键 (Key)"),
        QStringLiteral("原文"), QStringLiteral("译文")
    });
    m_resultTable->setAlternatingRowColors(true);
    m_resultTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_resultTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_resultTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_resultTable->verticalHeader()->setVisible(false);
    m_resultTable->setColumnWidth(0, 50);
    m_resultTable->setColumnWidth(1, 180);
    m_resultTable->setColumnWidth(2, 320);
    m_resultTable->horizontalHeader()->setStretchLastSection(true);
    m_resultTable->setWordWrap(true);
    m_resultTable->setTextElideMode(Qt::ElideNone);

    resultLayout->addWidget(m_resultTable);
    mainLayout->addWidget(m_resultGroupBox, 1);

    // -------- 5. 日志区 --------
    m_logGroupBox = new QGroupBox(QStringLiteral("📋 运行日志"), this);
    QVBoxLayout *logLayout = new QVBoxLayout(m_logGroupBox);

    m_logTextEdit = new QTextEdit(this);
    m_logTextEdit->setReadOnly(true);
    m_logTextEdit->setMaximumHeight(100);
    m_logTextEdit->setPlaceholderText(QStringLiteral("日志信息..."));
    logLayout->addWidget(m_logTextEdit);

    mainLayout->addWidget(m_logGroupBox);

    // -------- 状态栏 --------
    m_statusBarLabel = new QLabel(QStringLiteral(" 就绪"), this);
    statusBar()->addWidget(m_statusBarLabel);

    // 填充模式下拉框
    for (const auto &mode : m_modeManager->modes()) {
        m_modeComboBox->addItem(mode.name, mode.id);
    }
    m_modeComboBox->setCurrentIndex(m_modeManager->currentIndex());
}

void MainWindow::setupMenuBar()
{
    QMenu *toolsMenu = menuBar()->addMenu(QStringLiteral("工具(&T)"));

    QAction *properNounAction = toolsMenu->addAction(QStringLiteral("📚 专有名词库..."));
    connect(properNounAction, &QAction::triggered, this, &MainWindow::onOpenProperNounDialog);

    QAction *clearMemoryAction = toolsMenu->addAction(QStringLiteral("🗑 清空翻译记忆库"));
    connect(clearMemoryAction, &QAction::triggered, this, [this]() {
        auto reply = QMessageBox::question(this,
            QStringLiteral("确认清空"),
            QStringLiteral("确定要清空翻译记忆库吗？\n（共 %1 条缓存记录）\n此操作不可撤销。")
                .arg(m_translationMemory->totalEntries()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (reply == QMessageBox::Yes) {
            // 重新加载空文件即可（先删文件再重新加载）
            QFile::remove(TranslationMemory::filePath());
            m_translationMemory->load();
            updateMemoryStats();
            logMessage(QStringLiteral("翻译记忆库已清空。"));
        }
    });
}

void MainWindow::setupConnections()
{
    // API密钥
    connect(m_saveApiKeyBtn, &QPushButton::clicked, this, &MainWindow::onSaveApiKey);
    connect(m_clearApiKeyBtn, &QPushButton::clicked, this, &MainWindow::onClearApiKey);
    connect(m_apiKeyManager, &ApiKeyManager::apiKeyChanged, this, &MainWindow::onApiKeyChanged);
    connect(m_apiKeyManager, &ApiKeyManager::apiKeyCleared, this, [this]() {
        m_apiKeyEdit->clear();
        m_apiStatusLabel->setText(QStringLiteral("❌ 未设置"));
        m_apiStatusLabel->setStyleSheet("color: #c00;");
        m_engine->setApiKey(QString());
        updateControlStates();
        logMessage(QStringLiteral("API密钥已清除。"));
    });

    // 文件
    connect(m_browseFileBtn, &QPushButton::clicked, this, &MainWindow::onSelectFile);
    connect(m_validateFileBtn, &QPushButton::clicked, this, &MainWindow::onValidateFile);

    // 翻译控制
    connect(m_startBtn, &QPushButton::clicked, this, &MainWindow::onStartTranslation);
    connect(m_pauseResumeBtn, &QPushButton::clicked, this, &MainWindow::onPauseResumeTranslation);
    connect(m_cancelBtn, &QPushButton::clicked, this, &MainWindow::onCancelTranslation);
    connect(m_saveBtn, &QPushButton::clicked, this, &MainWindow::onSaveTranslatedFile);

    // 翻译模式切换
    connect(m_modeComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onModeChanged);

    // 专有名词
    connect(m_properNounBtn, &QPushButton::clicked, this, &MainWindow::onOpenProperNounDialog);

    // 翻译引擎
    connect(m_engine, &TranslationEngine::itemTranslated, this, &MainWindow::onItemTranslated);
    connect(m_engine, &TranslationEngine::batchStarted, this, &MainWindow::onBatchStarted);
    connect(m_engine, &TranslationEngine::allCompleted, this, &MainWindow::onAllCompleted);
    connect(m_engine, &TranslationEngine::translationPaused, this, &MainWindow::onTranslationPaused);
    connect(m_engine, &TranslationEngine::translationCancelled, this, &MainWindow::onTranslationCancelled);
    connect(m_engine, &TranslationEngine::errorOccurred, this, &MainWindow::onEngineError);
    connect(m_engine, &TranslationEngine::progressUpdated, this, &MainWindow::onProgressUpdated);

    // 记忆库统计更新
    connect(m_translationMemory, &TranslationMemory::statsChanged, this, [this](int, int) {
        updateMemoryStats();
    });

    // 补翻译模式切换
    connect(m_retryModeCheckBox, &QCheckBox::toggled, this, [this](bool checked) {
        if (m_sourceFilePath.isEmpty()) return;
        m_filterMode = checked ? JapaneseFilterMode::KanaOnly : JapaneseFilterMode::Standard;
        auto items = m_preprocessor->extractTranslatableItems(m_originalJson, m_filterMode);
        m_allItems = items;
        m_japaneseItemCount = items.size();
        populateTableWithOriginals();
        logMessage(QStringLiteral("模式切换: %1 → 需翻译%2条")
                       .arg(checked ? QStringLiteral("仅假名(补翻译)") : QStringLiteral("标准(全新翻译)"),
                            QString::number(items.size())));
    });
}

// ============================================================================
// API密钥管理
// ============================================================================

void MainWindow::loadApiKeyOnStartup()
{
    QString key = m_apiKeyManager->apiKey();
    if (!key.isEmpty()) {
        m_apiKeyEdit->setText(key);
        m_engine->setApiKey(key);
        m_apiStatusLabel->setText(QStringLiteral("✅ 已加载已保存的密钥"));
        m_apiStatusLabel->setStyleSheet("color: #0a0;");
        logMessage(QStringLiteral("已加载之前保存的API密钥。"));
    }
}

void MainWindow::onSaveApiKey()
{
    QString key = m_apiKeyEdit->text().trimmed();
    if (key.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请输入API密钥。"));
        return;
    }
    if (!ApiKeyManager::isValidFormat(key)) {
        auto reply = QMessageBox::question(
            this, QStringLiteral("密钥格式警告"),
            QStringLiteral("DeepSeek API密钥通常以\"sk-\"开头且长度≥20字符。\n"
                           "您输入的密钥格式似乎不正确。\n\n是否仍然保存？"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (reply != QMessageBox::Yes) return;
    }
    m_apiKeyManager->saveApiKey(key);
    m_engine->setApiKey(key);
    updateControlStates();
    logMessage(QStringLiteral("API密钥已保存。"));
}

void MainWindow::onClearApiKey() { m_apiKeyManager->clearApiKey(); }

void MainWindow::onApiKeyChanged(const QString &key)
{
    m_apiKeyEdit->setText(key);
    m_apiStatusLabel->setText(QStringLiteral("✅ 密钥已保存"));
    m_apiStatusLabel->setStyleSheet("color: #0a0;");
    m_engine->setApiKey(key);
    updateControlStates();
}

// ============================================================================
// 翻译模式切换
// ============================================================================

void MainWindow::onModeChanged(int index)
{
    if (index < 0 || index >= m_modeManager->modeCount()) return;

    m_modeManager->setCurrentModeByIndex(index);
    TranslationMode mode = m_modeManager->currentMode();

    m_engine->setModeId(mode.id);
    m_engine->setSystemPrompt(mode.systemPrompt);

    logMessage(QStringLiteral("翻译模式切换为: %1").arg(mode.name));
    m_statusBarLabel->setText(QStringLiteral(" 模式: %1 | 记忆库: %2条")
                                  .arg(mode.name).arg(m_translationMemory->totalEntries()));
}

// ============================================================================
// 专有名词对话框
// ============================================================================

void MainWindow::onOpenProperNounDialog()
{
    ProperNounDialog dialog(m_properNounManager, this);
    dialog.exec();
    updateControlStates();
    logMessage(QStringLiteral("专有名词库已更新，共 %1 条。").arg(m_properNounManager->entryCount()));
}

// ============================================================================
// 记忆库统计
// ============================================================================

void MainWindow::updateMemoryStats()
{
    int total = m_translationMemory->totalEntries();
    int hits = m_translationMemory->sessionHits();
    if (total > 0) {
        m_memoryStatsLabel->setText(
            QStringLiteral("📦 记忆库: %1条 | 本次命中: %2次").arg(total).arg(hits));
    } else {
        m_memoryStatsLabel->setText(QStringLiteral("📦 记忆库: （空）"));
    }
}

// ============================================================================
// 文件选择与验证
// ============================================================================

void MainWindow::onSelectFile()
{
    QString filePath = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择JSON文件"), QString(),
        QStringLiteral("JSON文件 (*.json);;所有文件 (*.*)"));
    if (filePath.isEmpty()) return;

    m_filePathEdit->setText(filePath);
    m_sourceFilePath = filePath;

    QFileInfo fi(filePath);
    m_outputFilePath = fi.absolutePath() + "/" + fi.completeBaseName() + "_translated.json";

    m_retryModeCheckBox->setChecked(false);
    m_filterMode = JapaneseFilterMode::Standard;

    onValidateFile();

    QString progPath = progressFilePath();
    if (QFile::exists(progPath)) {
        auto reply = QMessageBox::question(
            this, QStringLiteral("发现未完成的翻译"),
            QStringLiteral("检测到该文件有未完成的翻译进度。\n\n"
                           "是否恢复之前的翻译进度？"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        if (reply == QMessageBox::Yes) loadProgress();
        else deleteProgressFile();
    }
}

void MainWindow::onValidateFile()
{
    QString filePath = m_filePathEdit->text();
    if (filePath.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一个JSON文件。"));
        return;
    }

    QString errorMsg;
    if (!JsonPreprocessor::validateJsonFormat(filePath, errorMsg)) {
        m_fileInfoLabel->setText(QStringLiteral("❌ 格式无效"));
        m_fileInfoLabel->setStyleSheet("color: #c00; font-weight: bold;");
        QMessageBox::critical(this, QStringLiteral("格式验证失败"), errorMsg);
        return;
    }

    QJsonObject obj = m_preprocessor->loadFromFile(filePath, errorMsg);
    if (obj.isEmpty()) {
        m_fileInfoLabel->setText(QStringLiteral("❌ 加载失败"));
        m_fileInfoLabel->setStyleSheet("color: #c00; font-weight: bold;");
        QMessageBox::critical(this, QStringLiteral("加载失败"), errorMsg);
        return;
    }

    m_originalJson = obj;
    m_analysisResult = m_preprocessor->analyzeFile(obj);

    auto japaneseItems = m_preprocessor->extractTranslatableItems(obj, m_filterMode);
    m_japaneseItemCount = japaneseItems.size();
    m_allItems = japaneseItems;

    if (m_analysisResult.isPartiallyTranslated) {
        m_fileInfoLabel->setText(
            QStringLiteral("📊 部分翻译 | 总%1 | 未译%2 | 已译%3 | 非语言%4")
                .arg(m_analysisResult.totalPairs)
                .arg(m_analysisResult.japaneseCount)
                .arg(m_analysisResult.alreadyChineseCount)
                .arg(m_analysisResult.nonLanguageCount));
        m_fileInfoLabel->setStyleSheet("color: #f39c12; font-weight: bold;");
        m_retryModeCheckBox->setEnabled(true);

        if (!m_retryModeCheckBox->isChecked()) {
            auto reply = QMessageBox::question(
                this, QStringLiteral("检测到部分翻译文件"),
                QStringLiteral("该文件似乎已经部分翻译过：\n  • %1 条仍含假名（未翻译）\n  • %2 条已是中文（已翻译）\n\n"
                               "是否切换到「仅翻译失败条目」模式？")
                    .arg(m_analysisResult.japaneseCount).arg(m_analysisResult.alreadyChineseCount),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
            if (reply == QMessageBox::Yes) m_retryModeCheckBox->setChecked(true);
        }
    } else if (m_analysisResult.japaneseCount == 0) {
        m_fileInfoLabel->setText(QStringLiteral("✅ 无需翻译 - 无日语文本"));
        m_fileInfoLabel->setStyleSheet("color: #0a0; font-weight: bold;");
        m_retryModeCheckBox->setEnabled(false);
    } else {
        m_fileInfoLabel->setText(
            QStringLiteral("✅ 有效 - 共%1条，需翻译%2条，跳过%3条")
                .arg(m_analysisResult.totalPairs).arg(m_japaneseItemCount).arg(m_analysisResult.nonLanguageCount));
        m_fileInfoLabel->setStyleSheet("color: #0a0; font-weight: bold;");
    }

    populateTableWithOriginals();
    updateControlStates();
    logMessage(QStringLiteral("文件验证通过: %1 | 需翻译%2条")
                   .arg(QFileInfo(filePath).fileName()).arg(m_japaneseItemCount));

    m_statusBarLabel->setText(
        QStringLiteral(" 📂 %1 | 需翻译%2条 | 模式:%3")
            .arg(QFileInfo(filePath).fileName())
            .arg(m_japaneseItemCount)
            .arg(m_filterMode == JapaneseFilterMode::KanaOnly ? QStringLiteral("补翻译") : QStringLiteral("标准")));
}

void MainWindow::populateTableWithOriginals()
{
    m_resultTable->setRowCount(0);
    m_results.clear();

    for (auto it = m_originalJson.begin(); it != m_originalJson.end(); ++it) {
        TranslationResult r;
        r.key = it.key();
        r.originalValue = it.value().toString();

        bool needsTranslation;
        if (m_filterMode == JapaneseFilterMode::KanaOnly)
            needsTranslation = JsonPreprocessor::containsKana(r.originalValue);
        else
            needsTranslation = JsonPreprocessor::containsJapanese(r.originalValue);

        if (needsTranslation) {
            r.translatedValue = QString();
            r.success = false;
        } else {
            r.translatedValue = r.originalValue;
            r.success = true;
        }
        m_results.append(r);
    }

    for (int i = 0; i < m_results.size(); ++i) {
        const auto &result = m_results[i];
        int row = m_resultTable->rowCount();
        m_resultTable->insertRow(row);

        auto *noItem = new QTableWidgetItem(QString::number(i + 1));
        noItem->setTextAlignment(Qt::AlignCenter);
        m_resultTable->setItem(row, 0, noItem);
        m_resultTable->setItem(row, 1, new QTableWidgetItem(result.key));
        m_resultTable->setItem(row, 2, new QTableWidgetItem(result.originalValue));

        QTableWidgetItem *transItem;
        if (result.success) {
            transItem = new QTableWidgetItem(result.originalValue);
            if (JsonPreprocessor::containsJapanese(result.originalValue) &&
                !JsonPreprocessor::containsKana(result.originalValue)) {
                transItem->setForeground(QColor("#2980b9"));
                transItem->setToolTip(QStringLiteral("已是中文（已翻译）"));
            } else {
                transItem->setForeground(QColor("#888"));
                transItem->setToolTip(QStringLiteral("无需翻译（非日语文本）"));
            }
        } else {
            transItem = new QTableWidgetItem(QStringLiteral("⏳ 等待翻译..."));
            transItem->setForeground(QColor("#c90"));
        }
        m_resultTable->setItem(row, 3, transItem);
        m_resultTable->setRowHeight(row, 48);
    }
    m_resultTable->resizeRowsToContents();
}

// ============================================================================
// 翻译控制
// ============================================================================

void MainWindow::onStartTranslation()
{
    if (!m_apiKeyManager->hasApiKey() && m_apiKeyEdit->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("无法开始"), QStringLiteral("请先设置DeepSeek API密钥。"));
        return;
    }
    if (m_sourceFilePath.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("无法开始"), QStringLiteral("请先选择一个JSON文件。"));
        return;
    }

    QString errorMsg;
    QJsonObject obj = m_preprocessor->loadFromFile(m_sourceFilePath, errorMsg);
    if (obj.isEmpty()) {
        QMessageBox::critical(this, QStringLiteral("加载失败"), errorMsg);
        return;
    }

    m_originalJson = obj;
    auto japaneseItems = m_preprocessor->extractTranslatableItems(obj, m_filterMode);

    if (japaneseItems.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("无需翻译"),
            m_filterMode == JapaneseFilterMode::KanaOnly
                ? QStringLiteral("文件中没有包含假名的条目需要翻译。可能所有条目都已翻译完成！")
                : QStringLiteral("文件中没有包含日语的文本需要翻译。"));
        return;
    }

    m_japaneseItemCount = japaneseItems.size();
    m_allItems = japaneseItems;
    populateTableWithOriginals();

    auto batches = m_preprocessor->splitIntoBatches(japaneseItems, 800);
    m_translationMemory->resetSessionHits();
    updateMemoryStats();

    QString modeStr = m_filterMode == JapaneseFilterMode::KanaOnly ? QStringLiteral("补翻译") : QStringLiteral("全新翻译");
    logMessage(QStringLiteral("【%1模式|%2】翻译准备: 共%3条目，%4批次。")
                   .arg(modeStr).arg(m_modeManager->currentMode().name)
                   .arg(japaneseItems.size()).arg(batches.size()));

    m_engine->setMaxConcurrency(m_concurrencySpinBox->value());
    if (!m_apiKeyEdit->text().trimmed().isEmpty())
        m_engine->setApiKey(m_apiKeyEdit->text().trimmed());

    // 确保引擎使用最新的模式配置
    TranslationMode mode = m_modeManager->currentMode();
    m_engine->setModeId(mode.id);
    m_engine->setSystemPrompt(mode.systemPrompt);

    m_translationRunning = true;
    m_translationPaused = false;
    updateControlStates();

    m_progressBar->setValue(0);
    m_progressBar->setMaximum(japaneseItems.size());
    m_progressLabel->setText(QStringLiteral("0/%1").arg(japaneseItems.size()));

    deleteProgressFile();
    m_engine->startTranslation(batches);

    m_statusBarLabel->setText(QStringLiteral(" 🔄 %1 | %2 | 共%3项")
                                  .arg(modeStr, mode.name).arg(japaneseItems.size()));
}

void MainWindow::onPauseResumeTranslation()
{
    if (m_translationPaused) {
        m_translationPaused = false;
        m_engine->resumeTranslation();
        updateControlStates();
        logMessage(QStringLiteral("继续翻译..."));
    } else {
        m_translationPaused = true;
        m_engine->pauseTranslation();
        updateControlStates();
        m_pauseResumeBtn->setText(QStringLiteral("⏳ 暂停中..."));
        m_pauseResumeBtn->setEnabled(false);
        logMessage(QStringLiteral("正在暂停..."));
    }
}

void MainWindow::onCancelTranslation()
{
    auto reply = QMessageBox::question(this, QStringLiteral("确认取消"),
        QStringLiteral("取消翻译将丢失当前进度。建议使用\"暂停\"功能。\n\n确定要取消吗？"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (reply != QMessageBox::Yes) return;
    m_engine->cancelTranslation();
    deleteProgressFile();
}

void MainWindow::onSaveTranslatedFile()
{
    if (m_results.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("无数据"), QStringLiteral("没有翻译结果可以保存。"));
        return;
    }

    QJsonObject outputObj;
    for (const auto &result : m_results) {
        outputObj.insert(result.key,
                         result.translatedValue.isEmpty() ? result.originalValue : result.translatedValue);
    }

    QString filePath = QFileDialog::getSaveFileName(
        this, QStringLiteral("保存翻译结果"), m_outputFilePath,
        QStringLiteral("JSON文件 (*.json);;所有文件 (*.*)"));
    if (filePath.isEmpty()) return;

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::critical(this, QStringLiteral("保存失败"),
                              QStringLiteral("无法写入文件: %1\n%2").arg(filePath, file.errorString()));
        return;
    }

    QJsonDocument doc(outputObj);
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();

    m_outputFilePath = filePath;
    deleteProgressFile();

    logMessage(QStringLiteral("翻译结果已保存到: %1").arg(filePath));
    m_statusBarLabel->setText(QStringLiteral(" ✅ 已保存: %1").arg(filePath));
    QMessageBox::information(this, QStringLiteral("保存成功"),
                             QStringLiteral("翻译结果已保存到:\n%1\n\n共%2个键值对")
                                 .arg(filePath).arg(outputObj.size()));
}

// ============================================================================
// 翻译引擎回调
// ============================================================================

void MainWindow::onItemTranslated(const TranslationResult &result)
{
    int row = findTableRowByKey(result.key);
    if (row < 0) return;

    QTableWidgetItem *transItem = m_resultTable->item(row, 3);
    if (!transItem) return;

    if (result.success) {
        transItem->setText(result.translatedValue);
        if (result.errorMessage == QStringLiteral("[记忆库命中]")) {
            transItem->setForeground(QColor("#8e44ad")); // 紫色标记记忆库命中
            transItem->setToolTip(QStringLiteral("翻译记忆库命中（无需API调用）"));
        } else {
            transItem->setForeground(QColor("#0a0"));
            transItem->setToolTip(QStringLiteral("翻译成功"));
        }
    } else {
        transItem->setText(QStringLiteral("❌ %1").arg(result.errorMessage));
        transItem->setForeground(QColor("#c00"));
        transItem->setToolTip(result.errorMessage);
    }

    for (auto &r : m_results) {
        if (r.key == result.key) { r = result; break; }
    }

    m_resultTable->scrollToItem(transItem);
    m_resultTable->resizeRowToContents(row);

    static int autoSaveCounter = 0;
    if (++autoSaveCounter % 5 == 0) {
        saveProgress();
        updateMemoryStats();
    }
}

void MainWindow::onBatchStarted(int batchIndex, int totalBatches)
{
    m_batchLabel->setText(QStringLiteral("批次:%1/%2").arg(batchIndex).arg(totalBatches));
}

void MainWindow::onAllCompleted()
{
    m_translationRunning = false;
    m_translationPaused = false;
    deleteProgressFile();
    updateControlStates();
    updateMemoryStats();

    m_progressBar->setValue(m_progressBar->maximum());
    m_progressLabel->setText(QStringLiteral("✅ 完成!"));
    m_batchLabel->setText(QStringLiteral("全部完成"));

    int successCount = 0, failCount = 0;
    for (const auto &r : m_results) {
        bool needsTrans = (m_filterMode == JapaneseFilterMode::KanaOnly)
                              ? JsonPreprocessor::containsKana(r.originalValue)
                              : JsonPreprocessor::containsJapanese(r.originalValue);
        if (needsTrans) {
            if (r.success) successCount++; else failCount++;
        }
    }

    logMessage(QStringLiteral("翻译完成! 成功:%1 失败:%2 记忆库:%3条")
                   .arg(successCount).arg(failCount).arg(m_translationMemory->totalEntries()));
    m_statusBarLabel->setText(QStringLiteral(" ✅ 完成 | 成功%1 | 失败%2 | 记忆库%3条")
                                  .arg(successCount).arg(failCount).arg(m_translationMemory->totalEntries()));
    m_saveBtn->setEnabled(true);

    if (failCount > 0) {
        QMessageBox::warning(this, QStringLiteral("翻译完成（有%1条失败）").arg(failCount),
            QStringLiteral("仍有 %1 条翻译失败。\n\n"
                           "建议：保存当前结果后，重新加载文件，使用「仅翻译失败条目」模式再次处理。")
                .arg(failCount));
    } else {
        QMessageBox::information(this, QStringLiteral("翻译完成"),
            QStringLiteral("所有%1条文本翻译完成!\n\n请点击\"保存翻译结果\"保存文件。").arg(successCount));
    }
}

void MainWindow::onTranslationPaused()
{
    m_translationPaused = true;
    updateControlStates();
    saveProgress();

    int completed = 0;
    for (const auto &r : m_results) {
        bool needsTrans = (m_filterMode == JapaneseFilterMode::KanaOnly)
                              ? JsonPreprocessor::containsKana(r.originalValue)
                              : JsonPreprocessor::containsJapanese(r.originalValue);
        if (needsTrans && r.success) completed++;
    }

    m_progressLabel->setText(QStringLiteral("⏸ 已暂停 (%1/%2)").arg(completed).arg(m_japaneseItemCount));
    m_batchLabel->setText(QStringLiteral("已暂停"));
    logMessage(QStringLiteral("翻译已暂停。已完成: %1/%2").arg(completed).arg(m_japaneseItemCount));
    m_statusBarLabel->setText(QStringLiteral(" ⏸ 已暂停 | 完成%1/%2项").arg(completed).arg(m_japaneseItemCount));
    m_saveBtn->setEnabled(true);
}

void MainWindow::onTranslationCancelled()
{
    m_translationRunning = false;
    m_translationPaused = false;
    deleteProgressFile();
    updateControlStates();
    m_progressLabel->setText(QStringLiteral("⏹ 已取消"));
    m_batchLabel->setText(QStringLiteral("已取消"));
    logMessage(QStringLiteral("翻译已取消。"));
    m_statusBarLabel->setText(QStringLiteral(" ⏹ 翻译已取消"));
    m_saveBtn->setEnabled(true);
}

void MainWindow::onEngineError(const QString &errorMsg)
{
    logMessage(QStringLiteral("⚠️ 错误: %1").arg(errorMsg));
    m_statusBarLabel->setText(QStringLiteral(" ⚠️ %1").arg(errorMsg));
}

void MainWindow::onProgressUpdated(int completed, int total)
{
    m_progressBar->setMaximum(total);
    m_progressBar->setValue(completed);
    m_progressLabel->setText(QStringLiteral("%1/%2").arg(completed).arg(total));
}

// ============================================================================
// 进度持久化
// ============================================================================

QString MainWindow::progressFilePath() const
{
    if (m_sourceFilePath.isEmpty()) return {};
    QFileInfo fi(m_sourceFilePath);
    return fi.absolutePath() + "/" + fi.completeBaseName() + ".progress.json";
}

void MainWindow::saveProgress()
{
    if (m_sourceFilePath.isEmpty()) return;

    QJsonObject progressObj;
    progressObj["sourceFile"] = m_sourceFilePath;
    progressObj["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    progressObj["filterMode"] = (m_filterMode == JapaneseFilterMode::KanaOnly) ? "KanaOnly" : "Standard";
    progressObj["originalJson"] = QJsonDocument(m_originalJson).object();

    QJsonArray completedArr;
    for (const auto &result : m_results) {
        bool needsTrans = (m_filterMode == JapaneseFilterMode::KanaOnly)
                              ? JsonPreprocessor::containsKana(result.originalValue)
                              : JsonPreprocessor::containsJapanese(result.originalValue);
        if (needsTrans && result.success) {
            QJsonObject item;
            item["key"] = result.key;
            item["originalValue"] = result.originalValue;
            item["translatedValue"] = result.translatedValue;
            completedArr.append(item);
        }
    }
    progressObj["completedResults"] = completedArr;
    progressObj["completedCount"] = completedArr.size();
    progressObj["totalItems"] = m_japaneseItemCount;

    QFile file(progressFilePath());
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        file.write(QJsonDocument(progressObj).toJson(QJsonDocument::Indented));
        file.close();
    }
}

void MainWindow::loadProgress()
{
    QFile file(progressFilePath());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return;

    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    file.close();

    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        logMessage(QStringLiteral("进度文件损坏，将重新开始翻译。"));
        deleteProgressFile();
        return;
    }

    QJsonObject progressObj = doc.object();
    if (progressObj["sourceFile"].toString() != m_sourceFilePath) {
        logMessage(QStringLiteral("进度文件源路径不匹配。"));
        deleteProgressFile();
        return;
    }

    if (progressObj["filterMode"].toString() == "KanaOnly") {
        m_filterMode = JapaneseFilterMode::KanaOnly;
        m_retryModeCheckBox->setChecked(true);
    }

    QJsonArray completedArr = progressObj["completedResults"].toArray();
    for (const QJsonValue &val : completedArr) {
        QJsonObject item = val.toObject();
        QString key = item["key"].toString();
        int row = findTableRowByKey(key);
        if (row >= 0) {
            QTableWidgetItem *transItem = m_resultTable->item(row, 3);
            if (transItem) {
                transItem->setText(item["translatedValue"].toString());
                transItem->setForeground(QColor("#0a0"));
                transItem->setToolTip(QStringLiteral("已恢复"));
            }
        }
        for (auto &r : m_results) {
            if (r.key == key) { r.translatedValue = item["translatedValue"].toString(); r.success = true; break; }
        }
    }

    logMessage(QStringLiteral("已恢复%1条翻译进度。").arg(completedArr.size()));
}

void MainWindow::deleteProgressFile()
{
    QString path = progressFilePath();
    if (!path.isEmpty() && QFile::exists(path)) QFile::remove(path);
}

// ============================================================================
// 辅助方法
// ============================================================================

void MainWindow::updateControlStates()
{
    bool hasKey = !m_apiKeyEdit->text().trimmed().isEmpty() || m_apiKeyManager->hasApiKey();
    bool hasFile = !m_sourceFilePath.isEmpty();

    m_startBtn->setEnabled(hasKey && hasFile && !m_translationRunning);
    m_pauseResumeBtn->setEnabled(m_translationRunning);
    m_cancelBtn->setEnabled(m_translationRunning);

    if (m_translationPaused) {
        m_pauseResumeBtn->setText(QStringLiteral("▶ 继续翻译"));
        m_pauseResumeBtn->setStyleSheet(
            "QPushButton { background-color: #f39c12; color: white; border: none; "
            "font-weight: bold; padding: 8px 20px; min-height: 36px; }"
            "QPushButton:hover { background-color: #e67e22; }");
    } else if (m_translationRunning) {
        m_pauseResumeBtn->setText(QStringLiteral("⏸ 暂停"));
        m_pauseResumeBtn->setStyleSheet("QPushButton { padding: 8px 20px; min-height: 36px; }");
    }

    bool canEditFile = !m_translationRunning || m_translationPaused;
    m_browseFileBtn->setEnabled(canEditFile);
    m_validateFileBtn->setEnabled(canEditFile);
    m_apiKeyEdit->setEnabled(canEditFile);
    m_saveApiKeyBtn->setEnabled(canEditFile);
    m_clearApiKeyBtn->setEnabled(canEditFile);
    m_concurrencySpinBox->setEnabled(!m_translationRunning);
    m_retryModeCheckBox->setEnabled(canEditFile && m_analysisResult.isPartiallyTranslated);
    m_modeComboBox->setEnabled(!m_translationRunning);
    m_properNounBtn->setEnabled(canEditFile);
}

void MainWindow::logMessage(const QString &msg)
{
    QString timestamp = QDateTime::currentDateTime().toString("hh:mm:ss");
    m_logTextEdit->append(QString("[%1] %2").arg(timestamp, msg));
    if (m_logTextEdit->document()->blockCount() > 500) {
        QTextCursor cursor = m_logTextEdit->textCursor();
        cursor.movePosition(QTextCursor::Start);
        cursor.movePosition(QTextCursor::Down, QTextCursor::KeepAnchor, 100);
        cursor.removeSelectedText();
    }
}

int MainWindow::findTableRowByKey(const QString &key) const
{
    for (int row = 0; row < m_resultTable->rowCount(); ++row) {
        QTableWidgetItem *item = m_resultTable->item(row, 1);
        if (item && item->text() == key) return row;
    }
    return -1;
}
