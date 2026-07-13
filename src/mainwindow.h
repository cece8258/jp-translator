#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QTableWidget>
#include <QProgressBar>
#include <QTextEdit>
#include <QGroupBox>
#include <QSpinBox>
#include <QCheckBox>
#include <QComboBox>
#include <QJsonObject>
#include <QMenuBar>

#include "apikeymanager.h"
#include "jsonpreprocessor.h"
#include "translationengine.h"
#include "translationmemory.h"
#include "propernounmanager.h"
#include "translationmodemanager.h"

/**
 * @brief 日语翻译工具主窗口
 *
 * 功能：
 * - 多模式翻译（游戏/通用/文学 + 自定义）
 * - 翻译记忆库（自动缓存，跨会话复用）
 * - 专有名词库（文本预处理，防止错翻）
 * - 补翻译模式（仅翻译含假名的失败条目）
 */
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    // API密钥
    void onSaveApiKey();
    void onClearApiKey();
    void onApiKeyChanged(const QString &key);

    // 文件
    void onSelectFile();
    void onValidateFile();

    // 翻译控制
    void onStartTranslation();
    void onPauseResumeTranslation();
    void onCancelTranslation();
    void onSaveTranslatedFile();

    // 翻译引擎回调
    void onItemTranslated(const TranslationResult &result);
    void onBatchStarted(int batchIndex, int totalBatches);
    void onAllCompleted();
    void onTranslationPaused();
    void onTranslationCancelled();
    void onEngineError(const QString &errorMsg);
    void onProgressUpdated(int completed, int total);

    // 翻译模式
    void onModeChanged(int index);

    // 专有名词
    void onOpenProperNounDialog();

    // 记忆库统计
    void updateMemoryStats();

private:
    void setupUi();
    void setupMenuBar();
    void setupConnections();
    void updateControlStates();
    void logMessage(const QString &msg);
    int findTableRowByKey(const QString &key) const;
    void loadApiKeyOnStartup();
    void populateTableWithOriginals();
    void initManagers();

    // 进度持久化
    void saveProgress();
    void loadProgress();
    void deleteProgressFile();
    QString progressFilePath() const;

    // --- UI 组件 ---
    QGroupBox *m_apiGroupBox = nullptr;
    QLineEdit *m_apiKeyEdit = nullptr;
    QPushButton *m_saveApiKeyBtn = nullptr;
    QPushButton *m_clearApiKeyBtn = nullptr;
    QLabel *m_apiStatusLabel = nullptr;

    QGroupBox *m_fileGroupBox = nullptr;
    QLineEdit *m_filePathEdit = nullptr;
    QPushButton *m_browseFileBtn = nullptr;
    QPushButton *m_validateFileBtn = nullptr;
    QLabel *m_fileInfoLabel = nullptr;
    QCheckBox *m_retryModeCheckBox = nullptr;

    QGroupBox *m_controlGroupBox = nullptr;
    QPushButton *m_startBtn = nullptr;
    QPushButton *m_pauseResumeBtn = nullptr;
    QPushButton *m_cancelBtn = nullptr;
    QPushButton *m_saveBtn = nullptr;
    QProgressBar *m_progressBar = nullptr;
    QLabel *m_progressLabel = nullptr;
    QLabel *m_batchLabel = nullptr;
    QSpinBox *m_concurrencySpinBox = nullptr;

    // 新增: 模式选择
    QComboBox *m_modeComboBox = nullptr;
    QLabel *m_modeLabel = nullptr;

    // 新增: 专有名词按钮
    QPushButton *m_properNounBtn = nullptr;

    // 新增: 记忆库统计
    QLabel *m_memoryStatsLabel = nullptr;

    QGroupBox *m_resultGroupBox = nullptr;
    QTableWidget *m_resultTable = nullptr;

    QGroupBox *m_logGroupBox = nullptr;
    QTextEdit *m_logTextEdit = nullptr;

    QLabel *m_statusBarLabel = nullptr;

    // --- 核心组件 ---
    ApiKeyManager *m_apiKeyManager;
    JsonPreprocessor *m_preprocessor;
    TranslationEngine *m_engine;
    TranslationMemory *m_translationMemory;
    ProperNounManager *m_properNounManager;
    TranslationModeManager *m_modeManager;

    // --- 数据 ---
    QJsonObject m_originalJson;
    QVector<TranslationItem> m_allItems;
    QVector<TranslationResult> m_results;
    QString m_sourceFilePath;
    QString m_outputFilePath;
    bool m_translationRunning = false;
    bool m_translationPaused = false;
    int m_japaneseItemCount = 0;
    JapaneseFilterMode m_filterMode = JapaneseFilterMode::Standard;
    JsonAnalysisResult m_analysisResult;
};

#endif // MAINWINDOW_H
