#pragma once
// ============================================================================
//  BrowserLauncher —— 打开网页提问链接（EX2，借鉴 LPP BrowserLauncher）
//  优先使用本机 Microsoft Edge，失败/未安装时回退系统默认浏览器。
// ============================================================================
#include <QString>
#include <QUrl>

namespace qe {

class BrowserLauncher
{
public:
    static QString locateEdge();
    static bool open(const QUrl &url, QString *channel = nullptr, QString *error = nullptr);
};

} // namespace qe
