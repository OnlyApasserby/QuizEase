// ============================================================================
//  MineruParserPlugin.cpp —— MinerU v4 云端文档解析实现（拷贝自 LPP 并改造）
//  错误处理原则：鉴权 / 网络 / 超时 / 配额一律以中文原因 emit failed()，不静默降级。
// ============================================================================
#include "plugins/parser/mineru_parser/mineru_parser.h"

#include <QtCore/private/qzipreader_p.h>

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QtGlobal>

namespace qe {

namespace {

bool responseOk(const QJsonObject &root)
{
    const QJsonValue code = root.value(QStringLiteral("code"));
    if (code.isString())
        return code.toString() == QLatin1String("0");
    return code.toInt() == 0;
}

QString errorTextOf(const QJsonObject &root)
{
    const QJsonValue codeValue = root.value(QStringLiteral("code"));
    const QString message = root.value(QStringLiteral("msg")).toString();
    if (codeValue.isString()) {
        const QString code = codeValue.toString();
        if (code == QLatin1String("A0202"))
            return QStringLiteral("MinerU Token 无效（A0202）：请检查环境变量 MINERU_TOKEN 或设置页 Token。");
        if (code == QLatin1String("A0211"))
            return QStringLiteral("MinerU Token 已过期（A0211）：请在控制台重新生成后更新。");
        return QStringLiteral("MinerU 返回错误 %1：%2").arg(code, message);
    }
    switch (codeValue.toInt()) {
    case -60005: return QStringLiteral("文件超过 MinerU 的 200 MB 上限（-60005）。");
    case -60006: return QStringLiteral("文件页数超过 MinerU 的 200 页上限（-60006），请拆分后再导入。");
    case -60011: return QStringLiteral("MinerU 未取到有效文件（-60011），请重新导入。");
    case -60012: return QStringLiteral("MinerU 找不到该解析任务（-60012）。");
    case -60013: return QStringLiteral("MinerU 无权访问该解析任务（-60013）。");
    case -60018: return QStringLiteral("今日解析任务数已达上限（-60018），请稍后再试。");
    default: break;
    }
    return QStringLiteral("MinerU 返回错误 %1：%2")
        .arg(codeValue.toInt()).arg(message.isEmpty() ? QStringLiteral("无附加说明") : message);
}

QString pollStageText(const QString &state, int extracted, int total)
{
    if (state == QLatin1String("waiting-file")) return QStringLiteral("MinerU 正在等待文件接收完成…");
    if (state == QLatin1String("pending"))      return QStringLiteral("MinerU 排队中…");
    if (state == QLatin1String("converting"))   return QStringLiteral("MinerU 正在转换文档格式…");
    if (total > 0)
        return QStringLiteral("MinerU 解析中…（%1/%2 页）").arg(extracted).arg(total);
    return QStringLiteral("MinerU 解析中…");
}

} // namespace

MineruParserPlugin::MineruParserPlugin(QObject *parent)
    : IDocumentParser(parent)
    , m_network(new QNetworkAccessManager(this))
    , m_pollTimer(new QTimer(this))
{
    m_pollTimer->setInterval(kPollIntervalMs);
    connect(m_pollTimer, &QTimer::timeout, this, &MineruParserPlugin::pollOnce);
}

MineruParserPlugin::~MineruParserPlugin()
{
    m_canceled = true;
    stopPolling();
    if (m_reply) {
        QNetworkReply *reply = m_reply;
        m_reply = nullptr;
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
    delete m_uploadFile;
    m_uploadFile = nullptr;
    removeTemporaryZip();
}

QStringList MineruParserPlugin::supportedExtensions() const
{
    return { QStringLiteral("pdf"), QStringLiteral("doc"), QStringLiteral("docx"),
             QStringLiteral("ppt"), QStringLiteral("pptx"), QStringLiteral("xls"),
             QStringLiteral("xlsx"), QStringLiteral("png"), QStringLiteral("jpg"),
             QStringLiteral("jpeg"), QStringLiteral("webp"), QStringLiteral("bmp") };
}

bool MineruParserPlugin::canParse(const QString &filePath) const
{
    const QFileInfo info(filePath);
    if (!info.exists() || !info.isFile())
        return false;
    return supportedExtensions().contains(info.suffix().toLower());
}

QString MineruParserPlugin::token() const
{
    const QString env = qEnvironmentVariable("MINERU_TOKEN").trimmed();
    if (!env.isEmpty())
        return env;
    QSettings settings(QStringLiteral("QuizEase"), QStringLiteral("QuizEase"));
    return settings.value(QStringLiteral("mineru/token")).toString().trimmed();
}

QString MineruParserPlugin::normalizedBaseUrl() const
{
    QSettings settings(QStringLiteral("QuizEase"), QStringLiteral("QuizEase"));
    QString base = settings.value(QStringLiteral("mineru/baseUrl"),
                                  QStringLiteral("https://mineru.net/api/v4")).toString().trimmed();
    while (base.endsWith(QLatin1Char('/')))
        base.chop(1);
    return base;
}

QString MineruParserPlugin::extractMarkdown(const QString &zipPath, QString *errorMessage)
{
    QZipReader reader(zipPath);
    if (!reader.isReadable()) {
        if (errorMessage) *errorMessage = QStringLiteral("无法读取解析结果包：%1").arg(zipPath);
        return QString();
    }
    QString target;
    const QList<QZipReader::FileInfo> entries = reader.fileInfoList();
    for (const QZipReader::FileInfo &info : entries) {
        if (!info.isFile) continue;
        if (info.filePath.compare(QLatin1String("full.md"), Qt::CaseInsensitive) == 0) {
            target = info.filePath;
            break;
        }
        if (target.isEmpty() && info.filePath.endsWith(QLatin1String(".md"), Qt::CaseInsensitive))
            target = info.filePath;
    }
    if (target.isEmpty()) {
        reader.close();
        if (errorMessage) *errorMessage = QStringLiteral("解析结果包中未找到 Markdown 正文。");
        return QString();
    }
    const QByteArray data = reader.fileData(target);
    reader.close();
    if (data.isEmpty()) {
        if (errorMessage) *errorMessage = QStringLiteral("解析结果包中的 Markdown 为空。");
        return QString();
    }
    return QString::fromUtf8(data);
}

void MineruParserPlugin::parse(const QString &filePath)
{
    if (isBusy()) {
        emit failed(QStringLiteral("上一个解析任务尚未结束，请稍候或点击「取消解析」。"));
        return;
    }
    const QFileInfo info(filePath);
    if (!info.exists() || !info.isFile()) {
        emit failed(QStringLiteral("文件不存在或不是普通文件：%1").arg(filePath));
        return;
    }
    if (!canParse(filePath)) {
        emit failed(QStringLiteral("不支持的文件格式：%1").arg(info.suffix()));
        return;
    }
    if (token().isEmpty()) {
        emit failed(QStringLiteral("尚未配置 MinerU Token：请设置环境变量 MINERU_TOKEN "
                                   "或在「设置 → MinerU Token」中填写。"));
        return;
    }

    m_canceled = false;
    m_filePath = info.absoluteFilePath();
    m_fileName = info.fileName();
    m_uploadUrl.clear();
    m_batchId.clear();
    m_zipUrl.clear();
    m_pageCount = 0;
    m_totalPages = 0;
    m_pollCount = 0;

    emit progressChanged(5, QStringLiteral("正在申请上传链接…"));
    requestUploadUrl();
}

void MineruParserPlugin::cancel()
{
    if (!isBusy() && !m_pollTimer->isActive()) {
        emit canceled();
        return;
    }
    m_canceled = true;
    stopPolling();
    if (m_reply) {
        QNetworkReply *reply = m_reply;
        m_reply = nullptr;
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
    if (m_uploadFile) {
        if (m_uploadFile->isOpen()) m_uploadFile->close();
        m_uploadFile->deleteLater();
        m_uploadFile = nullptr;
    }
    removeTemporaryZip();
    emit canceled();
}

void MineruParserPlugin::requestUploadUrl()
{
    const QUrl url(normalizedBaseUrl() + QStringLiteral("/file-urls/batch"));
    if (!url.isValid()) {
        finishWithError(QStringLiteral("MinerU 接口地址无效。"));
        return;
    }
    QJsonObject file;
    file.insert(QStringLiteral("name"), m_fileName);
    file.insert(QStringLiteral("is_ocr"), true);
    QJsonArray files;
    files.append(file);
    QJsonObject payload;
    payload.insert(QStringLiteral("enable_formula"), true);
    payload.insert(QStringLiteral("enable_table"), true);
    payload.insert(QStringLiteral("language"), QStringLiteral("ch"));
    payload.insert(QStringLiteral("files"), files);

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("Authorization", QByteArray("Bearer ") + token().toUtf8());
    request.setTransferTimeout(30000);
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);

    QNetworkReply *reply = m_network->post(request, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, &MineruParserPlugin::handleUploadUrlReply);
}

void MineruParserPlugin::handleUploadUrlReply()
{
    QByteArray body; int networkError = 0; int status = 0;
    if (!consumeReply(&body, &networkError, &status)) return;
    if (m_canceled) return;
    if (networkError != int(QNetworkReply::NoError) || status >= 400) {
        const QJsonObject root = QJsonDocument::fromJson(body).object();
        finishWithError(QStringLiteral("申请 MinerU 上传链接失败：%1")
                            .arg(root.isEmpty() ? QStringLiteral("HTTP %1").arg(status)
                                                : errorTextOf(root)));
        return;
    }
    const QJsonObject root = QJsonDocument::fromJson(body).object();
    if (!responseOk(root)) {
        finishWithError(errorTextOf(root));
        return;
    }
    const QJsonObject data = root.value(QStringLiteral("data")).toObject();
    m_batchId = data.value(QStringLiteral("batch_id")).toString();
    const QJsonArray urls = data.value(QStringLiteral("file_urls")).toArray();
    if (m_batchId.isEmpty() || urls.isEmpty()) {
        finishWithError(QStringLiteral("MinerU 未返回有效的上传链接，请稍后重试。"));
        return;
    }
    m_uploadUrl = urls.at(0).toString();
    startUpload();
}

void MineruParserPlugin::startUpload()
{
    m_uploadFile = new QFile(m_filePath, this);
    if (!m_uploadFile->open(QIODevice::ReadOnly)) {
        finishWithError(QStringLiteral("无法读取要上传的文件：%1").arg(m_filePath));
        return;
    }
    emit progressChanged(20, QStringLiteral("正在上传文件…"));
    QNetworkRequest request{QUrl(m_uploadUrl)};
    request.setTransferTimeout(0);
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    QNetworkReply *reply = m_network->put(request, m_uploadFile);
    m_reply = reply;
    connect(reply, &QNetworkReply::uploadProgress, this, [this](qint64 sent, qint64 total) {
        if (total <= 0) return;
        emit progressChanged(20 + int(sent * 40 / total), QStringLiteral("正在上传文件…"));
    });
    connect(reply, &QNetworkReply::finished, this, &MineruParserPlugin::handleUploadReply);
}

void MineruParserPlugin::handleUploadReply()
{
    QByteArray body; int networkError = 0; int status = 0;
    if (!consumeReply(&body, &networkError, &status)) return;
    if (m_uploadFile) {
        if (m_uploadFile->isOpen()) m_uploadFile->close();
        m_uploadFile->deleteLater();
        m_uploadFile = nullptr;
    }
    if (m_canceled) return;
    if (networkError != int(QNetworkReply::NoError) || status >= 400) {
        finishWithError(QStringLiteral("上传文件到 MinerU 失败（HTTP %1）：%2")
                            .arg(status).arg(QString::fromUtf8(body).left(200)));
        return;
    }
    emit progressChanged(60, QStringLiteral("文件已提交，等待 MinerU 解析…"));
    m_pollCount = 0;
    pollOnce();
    m_pollTimer->start();
}

void MineruParserPlugin::pollOnce()
{
    if (m_batchId.isEmpty()) {
        finishWithError(QStringLiteral("解析任务标识丢失，请重新导入。"));
        return;
    }
    ++m_pollCount;
    if (m_pollCount > kMaxPollCount) {
        finishWithError(QStringLiteral("MinerU 解析超时（已等待约 %1 分钟），请稍后重试。")
                            .arg(kMaxPollCount * kPollIntervalMs / 60000));
        return;
    }
    const QUrl url(normalizedBaseUrl() + QStringLiteral("/extract-results/batch/") + m_batchId);
    QNetworkRequest request(url);
    request.setRawHeader("Authorization", QByteArray("Bearer ") + token().toUtf8());
    request.setTransferTimeout(30000);
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    QNetworkReply *reply = m_network->get(request);
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, &MineruParserPlugin::handlePollReply);
}

void MineruParserPlugin::handlePollReply()
{
    QByteArray body; int networkError = 0; int status = 0;
    if (!consumeReply(&body, &networkError, &status)) return;
    if (m_canceled) return;
    if (networkError != int(QNetworkReply::NoError) || status >= 400) {
        finishWithError(QStringLiteral("查询 MinerU 解析状态失败：HTTP %1%2")
                            .arg(status)
                            .arg(status == 401 ? QStringLiteral("（请检查 Token 是否正确）") : QString()));
        return;
    }
    const QJsonObject root = QJsonDocument::fromJson(body).object();
    if (!responseOk(root)) {
        finishWithError(errorTextOf(root));
        return;
    }
    const QJsonArray results = root.value(QStringLiteral("data"))
                                   .toObject().value(QStringLiteral("extract_result")).toArray();
    if (results.isEmpty()) {
        finishWithError(QStringLiteral("MinerU 未返回解析结果，请稍后重试。"));
        return;
    }
    const QJsonObject item = results.at(0).toObject();
    const QString state = item.value(QStringLiteral("state")).toString();
    const QJsonObject progress = item.value(QStringLiteral("extract_progress")).toObject();
    const int extracted = progress.value(QStringLiteral("extracted_pages")).toInt();
    const int total = progress.value(QStringLiteral("total_pages")).toInt();

    if (total > 0)
        m_totalPages = total;

    if (state == QLatin1String("done")) {
        m_pageCount = total > 0 ? total : m_totalPages;
        m_zipUrl = item.value(QStringLiteral("full_zip_url")).toString();
        if (m_zipUrl.isEmpty()) {
            finishWithError(QStringLiteral("MinerU 未返回结果包地址，请稍后重试。"));
            return;
        }
        startDownload();
        return;
    }
    if (state == QLatin1String("failed")) {
        const QString reason = item.value(QStringLiteral("err_msg")).toString();
        finishWithError(QStringLiteral("MinerU 解析失败：%1")
                            .arg(reason.isEmpty() ? QStringLiteral("未提供失败原因") : reason));
        return;
    }
    int percent = 60;
    if (total > 0) percent = 60 + qBound(0, extracted * 30 / total, 30);
    emit progressChanged(percent, pollStageText(state, extracted, total));
}

void MineruParserPlugin::startDownload()
{
    stopPolling();
    emit progressChanged(90, QStringLiteral("正在下载解析结果…"));
    QNetworkRequest request{QUrl(m_zipUrl)};
    request.setTransferTimeout(0);
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    QNetworkReply *reply = m_network->get(request);
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, &MineruParserPlugin::handleDownloadReply);
}

void MineruParserPlugin::handleDownloadReply()
{
    QByteArray body; int networkError = 0; int status = 0;
    if (!consumeReply(&body, &networkError, &status)) return;
    if (m_canceled) return;
    if (networkError != int(QNetworkReply::NoError) || status >= 400) {
        finishWithError(QStringLiteral("下载 MinerU 解析结果失败（HTTP %1）。").arg(status));
        return;
    }
    if (body.isEmpty()) {
        finishWithError(QStringLiteral("MinerU 返回的解析结果包为空。"));
        return;
    }
    emit progressChanged(95, QStringLiteral("正在提取 Markdown 正文…"));
    m_zipPath = QDir::temp().filePath(
        QStringLiteral("qe_mineru_%1.zip").arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
    QFile zipFile(m_zipPath);
    if (!zipFile.open(QIODevice::WriteOnly)) {
        m_zipPath.clear();
        finishWithError(QStringLiteral("无法写入临时文件，请检查磁盘剩余空间。"));
        return;
    }
    zipFile.write(body);
    zipFile.close();

    QString error;
    const QString markdown = extractMarkdown(m_zipPath, &error);
    removeTemporaryZip();
    if (markdown.trimmed().isEmpty()) {
        finishWithError(error.isEmpty() ? QStringLiteral("未能从解析结果中提取到正文。") : error);
        return;
    }
    QFileInfo fi(m_filePath);
    ParseResult result;
    result.markdown = markdown;
    result.pageCount = m_pageCount;
    result.format = fi.suffix().toLower();
    emit progressChanged(100, QStringLiteral("MinerU 解析完成。"));
    emit parsed(result);
}

void MineruParserPlugin::finishWithError(const QString &message)
{
    stopPolling();
    if (m_reply) {
        QNetworkReply *reply = m_reply;
        m_reply = nullptr;
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
    if (m_uploadFile) {
        if (m_uploadFile->isOpen()) m_uploadFile->close();
        m_uploadFile->deleteLater();
        m_uploadFile = nullptr;
    }
    removeTemporaryZip();
    emit failed(message);
}

void MineruParserPlugin::stopPolling()
{
    if (m_pollTimer) m_pollTimer->stop();
}

void MineruParserPlugin::removeTemporaryZip()
{
    if (m_zipPath.isEmpty()) return;
    QFile::remove(m_zipPath);
    m_zipPath.clear();
}

bool MineruParserPlugin::consumeReply(QByteArray *body, int *networkError, int *httpStatus)
{
    QNetworkReply *reply = m_reply;
    if (!reply) return false;
    m_reply = nullptr;
    if (body) *body = reply->readAll();
    if (networkError) *networkError = int(reply->error());
    if (httpStatus) *httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    reply->deleteLater();
    return true;
}

} // namespace qe
