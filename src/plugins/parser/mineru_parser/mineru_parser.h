#pragma once
// ============================================================================
//  MineruParserPlugin —— MinerU 云端文档解析插件
//  拷贝自 LPP 的 MineruService 并改造为实现 IDocumentParser 契约。
//  链路：POST /file-urls/batch -> PUT 签名URL -> 轮询 -> 下载 ZIP -> full.md
//  Token：优先环境变量 MINERU_TOKEN，其次 QSettings（用户确认 #2）
//  官方限制：单文件 ≤ 200 MB、≤ 200 页；支持 PDF/图片/Doc/Docx/Ppt/Pptx/Xls/Xlsx
// ============================================================================
#include "api/idocumentparser.h"

#include <QFile>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QtPlugin>

class QNetworkAccessManager;
class QNetworkReply;
class QTimer;

namespace qe {

class MineruParserPlugin : public IDocumentParser
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "quizease.IDocumentParser/1.0")
    Q_INTERFACES(qe::IDocumentParser)

public:
    static constexpr int kPollIntervalMs = 10000;
    static constexpr int kMaxPollCount = 60;

    explicit MineruParserPlugin(QObject *parent = nullptr);
    ~MineruParserPlugin() override;

    QString pluginId() const override { return QStringLiteral("parser.mineru"); }
    QString displayName() const override { return QStringLiteral("MinerU 云端文档解析"); }
    QString pluginKind() const override { return QStringLiteral("parser"); }

    QStringList supportedExtensions() const override;
    bool canParse(const QString &filePath) const override;
    void parse(const QString &filePath) override;
    void cancel() override;

    // 从结果 ZIP 中取出 Markdown 正文（静态纯函数，便于单元测试）
    static QString extractMarkdown(const QString &zipPath, QString *errorMessage = nullptr);

private:
    void requestUploadUrl();
    void handleUploadUrlReply();
    void startUpload();
    void handleUploadReply();
    void pollOnce();
    void handlePollReply();
    void startDownload();
    void handleDownloadReply();

    void finishWithError(const QString &message);
    void stopPolling();
    void removeTemporaryZip();
    bool consumeReply(QByteArray *body, int *networkError, int *httpStatus);
    QString normalizedBaseUrl() const;
    QString token() const;
    bool isBusy() const { return m_reply != nullptr; }

    QNetworkAccessManager *m_network = nullptr;
    QNetworkReply *m_reply = nullptr;
    QTimer *m_pollTimer = nullptr;
    QFile *m_uploadFile = nullptr;

    QString m_filePath;
    QString m_fileName;
    QString m_uploadUrl;
    QString m_batchId;
    QString m_zipUrl;
    QString m_zipPath;
    int m_pageCount = 0;
    int m_totalPages = 0;       // 轮询中记录的总页数（done 时 extract_progress 可能不含 total_pages）
    int m_pollCount = 0;
    bool m_canceled = false;
};

} // namespace qe
