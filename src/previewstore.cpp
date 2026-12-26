#include "previewstore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
constexpr int ScreenMargin = 24;
constexpr int DefaultWidth = 480;

QString defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/peeksable/previews.json"_L1;
}
}

PreviewStore::PreviewStore(QObject *parent)
    : PreviewStore(defaultPath(), parent)
{
}

PreviewStore::PreviewStore(const QString &path, QObject *parent)
    : QAbstractListModel(parent)
    , m_path(path)
{
    // Neither timer restarts while running, so a window that keeps changing its title
    // (a terminal spinner, for example) cannot postpone the work forever.
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(2000);
    connect(&m_saveTimer, &QTimer::timeout, this, &PreviewStore::save);

    // New windows get their title and application id shortly after they appear.
    m_rematchTimer.setSingleShot(true);
    m_rematchTimer.setInterval(300);
    connect(&m_rematchTimer, &QTimer::timeout, this, &PreviewStore::rematch);

    load();
}

PreviewStore::~PreviewStore()
{
    if (m_saveTimer.isActive()) {
        save();
    }
}

int PreviewStore::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_previews.size();
}

int PreviewStore::count() const
{
    return m_previews.size();
}

QVariant PreviewStore::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const Preview &preview = m_previews.at(index.row());
    switch (role) {
    case PreviewIdRole:
        return preview.id;
    case WindowIdRole:
        return preview.windowId;
    case AppNameRole:
        return preview.appName;
    case SourceTitleRole:
        return preview.title;
    case SourceIconRole:
        return preview.icon;
    case GeometryRole:
        return preview.geometry;
    case ScreenNameRole:
        return preview.screen;
    case MinimizedRole:
        return preview.minimized;
    }
    return {};
}

QHash<int, QByteArray> PreviewStore::roleNames() const
{
    return {
        {PreviewIdRole, "previewId"},
        {WindowIdRole, "windowId"},
        {AppNameRole, "appName"},
        {SourceTitleRole, "sourceTitle"},
        {SourceIconRole, "sourceIcon"},
        {GeometryRole, "savedGeometry"},
        {ScreenNameRole, "screenName"},
        {MinimizedRole, "minimized"},
    };
}

QAbstractItemModel *PreviewStore::windows() const
{
    return m_windows;
}

void PreviewStore::setWindows(QAbstractItemModel *windows)
{
    if (m_windows == windows) {
        return;
    }
    if (m_windows) {
        disconnect(m_windows, nullptr, this, nullptr);
    }
    m_windows = windows;
    if (m_windows) {
        connect(m_windows, &QAbstractItemModel::rowsInserted, this, &PreviewStore::scheduleRematch);
        connect(m_windows, &QAbstractItemModel::rowsRemoved, this, &PreviewStore::scheduleRematch);
        connect(m_windows, &QAbstractItemModel::modelReset, this, &PreviewStore::scheduleRematch);
        connect(m_windows, &QAbstractItemModel::dataChanged, this, &PreviewStore::scheduleRematch);
    }
    scheduleRematch();
    Q_EMIT windowsChanged();
}

QStringList PreviewStore::boundWindows() const
{
    QStringList ids;
    for (const Preview &preview : m_previews) {
        if (!preview.windowId.isEmpty()) {
            ids << preview.windowId;
        }
    }
    return ids;
}

bool PreviewStore::hidden() const
{
    return m_hidden;
}

void PreviewStore::setHidden(bool hidden)
{
    if (m_hidden == hidden) {
        return;
    }
    m_hidden = hidden;
    scheduleSave();
    Q_EMIT hiddenChanged();
}

void PreviewStore::addWindow(const QString &windowId, const QString &screenName, const QSize &screenSize)
{
    if (boundWindows().contains(windowId)) {
        return;
    }
    const QList<SourceWindow> windows = readWindows();
    const auto window = std::ranges::find(windows, windowId, &SourceWindow::id);
    if (window == windows.end()) {
        return;
    }

    const auto waiting = std::ranges::find_if(m_previews, [&](const Preview &preview) {
        return preview.windowId.isEmpty() && preview.appId == window->appId;
    });
    int row = std::distance(m_previews.begin(), waiting);
    if (waiting == m_previews.end()) {
        Preview preview;
        preview.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        preview.appId = window->appId;
        preview.screen = screenName;
        preview.geometry = defaultGeometry(*window, screenName, screenSize);
        beginInsertRows({}, row, row);
        m_previews.append(preview);
        endInsertRows();
        Q_EMIT countChanged();
    }
    bind(row, *window);
    Q_EMIT boundWindowsChanged();
    scheduleSave();
    setHidden(false);
}

void PreviewStore::removeWindow(const QString &windowId)
{
    const auto it = std::ranges::find(m_previews, windowId, &Preview::windowId);
    if (!windowId.isEmpty() && it != m_previews.end()) {
        removeRow(std::distance(m_previews.begin(), it));
    }
}

void PreviewStore::remove(const QString &previewId)
{
    if (const int row = rowOf(previewId); row >= 0) {
        removeRow(row);
    }
}

void PreviewStore::removeRow(int row)
{
    beginRemoveRows({}, row, row);
    m_previews.removeAt(row);
    endRemoveRows();
    Q_EMIT countChanged();
    Q_EMIT boundWindowsChanged();
    scheduleSave();
}

void PreviewStore::setGeometry(const QString &previewId, const QString &screenName, const QRect &geometry)
{
    const int row = rowOf(previewId);
    if (row < 0 || (m_previews[row].geometry == geometry && m_previews[row].screen == screenName)) {
        return;
    }
    m_previews[row].geometry = geometry;
    m_previews[row].screen = screenName;
    Q_EMIT dataChanged(index(row), index(row), {GeometryRole, ScreenNameRole});
    scheduleSave();
}

void PreviewStore::setMinimized(const QString &previewId, bool minimized)
{
    const int row = rowOf(previewId);
    if (row < 0 || m_previews[row].minimized == minimized) {
        return;
    }
    m_previews[row].minimized = minimized;
    Q_EMIT dataChanged(index(row), index(row), {MinimizedRole});
    scheduleSave();
}

double PreviewStore::titleSimilarity(const QString &a, const QString &b)
{
    if (a == b) {
        return 2;
    }
    static const QRegularExpression separators(u"[^\\p{L}\\p{N}]+"_s);
    const auto words = [](const QString &title) {
        const QStringList list = title.toCaseFolded().split(separators, Qt::SkipEmptyParts);
        return QSet<QString>(list.begin(), list.end());
    };
    const QSet<QString> wordsA = words(a);
    const QSet<QString> wordsB = words(b);
    const int total = wordsA.size() + wordsB.size();
    return total ? 2.0 * QSet<QString>(wordsA).intersect(wordsB).size() / total : 0;
}

void PreviewStore::scheduleRematch()
{
    if (!m_rematchTimer.isActive()) {
        m_rematchTimer.start();
    }
}

void PreviewStore::rematch()
{
    m_rematchTimer.stop();
    const QStringList boundBefore = boundWindows();
    const QList<SourceWindow> windows = readWindows();

    // Refresh previews whose window is still open; release those whose window has closed.
    for (int row = 0; row < m_previews.size(); ++row) {
        Preview &preview = m_previews[row];
        if (preview.windowId.isEmpty()) {
            continue;
        }
        const auto window = std::ranges::find(windows, preview.windowId, &SourceWindow::id);
        if (window != windows.end()) {
            bind(row, *window);
        } else {
            // Wait for a new window. Jumping to another window of the same application that
            // happened to be open would show something the user did not pick.
            preview.ignored = m_lastSeen;
            preview.windowId.clear();
            Q_EMIT dataChanged(index(row), index(row), {WindowIdRole});
        }
    }

    // Give waiting previews the best matching window that nobody else shows.
    struct Match {
        double score;
        int row;
        int window;
    };
    QList<Match> matches;
    QStringList taken = boundWindows();
    for (int row = 0; row < m_previews.size(); ++row) {
        const Preview &preview = m_previews.at(row);
        if (!preview.windowId.isEmpty()) {
            continue;
        }
        for (int i = 0; i < windows.size(); ++i) {
            if (windows.at(i).appId == preview.appId && !preview.ignored.contains(windows.at(i).id)) {
                matches.append({titleSimilarity(preview.title, windows.at(i).title), row, i});
            }
        }
    }
    std::ranges::stable_sort(matches, std::greater{}, &Match::score);
    for (const Match &match : std::as_const(matches)) {
        const SourceWindow &window = windows.at(match.window);
        if (m_previews.at(match.row).windowId.isEmpty() && !taken.contains(window.id)) {
            taken << window.id;
            bind(match.row, window);
        }
    }

    m_lastSeen.clear();
    for (const SourceWindow &window : windows) {
        m_lastSeen.insert(window.id);
    }
    if (boundWindows() != boundBefore) {
        Q_EMIT boundWindowsChanged();
    }
}

void PreviewStore::bind(int row, const SourceWindow &window)
{
    Preview &preview = m_previews[row];
    if (preview.windowId == window.id && preview.title == window.title) {
        return;
    }
    preview.windowId = window.id;
    preview.appName = window.appName;
    preview.title = window.title;
    preview.icon = window.icon;
    preview.ignored.clear();
    Q_EMIT dataChanged(index(row), index(row), {WindowIdRole, AppNameRole, SourceTitleRole, SourceIconRole});
    scheduleSave();
}

QList<PreviewStore::SourceWindow> PreviewStore::readWindows() const
{
    QList<SourceWindow> windows;
    if (!m_windows) {
        return windows;
    }
    const QHash<int, QByteArray> names = m_windows->roleNames();
    const int idRole = names.key("WinIdList", -1);
    const int appIdRole = names.key("AppId", -1);
    const int appNameRole = names.key("AppName", -1);
    const int geometryRole = names.key("Geometry", -1);
    const int mappedRole = names.key("IsMapped", -1); // not in older Plasma versions
    for (int row = 0; row < m_windows->rowCount(); ++row) {
        const QModelIndex index = m_windows->index(row, 0);
        const QVariantList ids = index.data(idRole).toList();
        const QString appId = index.data(appIdRole).toString();
        if (ids.isEmpty() || appId.isEmpty()) {
            continue; // a launcher, or a window that is still starting
        }
        if (mappedRole != -1 && !index.data(mappedRole).toBool()) {
            continue; // announced but not shown yet: KWin refuses to stream it
        }
        windows.append({
            .id = ids.constFirst().toString(),
            .appId = appId,
            .appName = index.data(appNameRole).toString(),
            .title = index.data(Qt::DisplayRole).toString(),
            .icon = index.data(Qt::DecorationRole),
            .geometry = index.data(geometryRole).toRect(),
        });
    }
    return windows;
}

QRect PreviewStore::defaultGeometry(const SourceWindow &window, const QString &screenName, const QSize &screenSize) const
{
    const QSize source = window.geometry.isEmpty() ? QSize(16, 10) : window.geometry.size();
    const int width = std::min(DefaultWidth, screenSize.width() / 3);
    const QSize size(width, width * source.height() / source.width());

    // Bottom right corner, or the first free spot above it.
    QRect geometry({screenSize.width() - size.width() - ScreenMargin, screenSize.height() - size.height() - ScreenMargin}, size);
    for (int tries = 0; tries < m_previews.size(); ++tries) {
        const auto blocking = std::ranges::find_if(m_previews, [&](const Preview &preview) {
            return preview.screen == screenName && preview.geometry.intersects(geometry);
        });
        if (blocking == m_previews.end()) {
            break;
        }
        geometry.moveBottom(blocking->geometry.top() - ScreenMargin);
    }
    geometry.moveTop(std::max(geometry.top(), ScreenMargin));
    return geometry;
}

int PreviewStore::rowOf(const QString &previewId) const
{
    const auto it = std::ranges::find(m_previews, previewId, &Preview::id);
    return it == m_previews.end() ? -1 : std::distance(m_previews.begin(), it);
}

void PreviewStore::load()
{
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    QJsonParseError error;
    const QJsonObject root = QJsonDocument::fromJson(file.readAll(), &error).object();
    if (error.error != QJsonParseError::NoError) {
        // Keep the unreadable file: the next save would otherwise overwrite it.
        qWarning("Ignoring %s: %s", qPrintable(m_path), qPrintable(error.errorString()));
        QFile::remove(m_path + ".broken"_L1);
        QFile::copy(m_path, m_path + ".broken"_L1);
        return;
    }
    m_hidden = root["hidden"_L1].toBool();
    const QJsonArray previews = root["previews"_L1].toArray();
    for (const QJsonValue &value : previews) {
        const QJsonObject object = value.toObject();
        Preview preview;
        preview.id = object["id"_L1].toString();
        preview.appId = object["appId"_L1].toString();
        preview.appName = object["appName"_L1].toString();
        preview.title = object["title"_L1].toString();
        preview.screen = object["screen"_L1].toString();
        preview.geometry = QRect(object["x"_L1].toInt(), object["y"_L1].toInt(), object["width"_L1].toInt(), object["height"_L1].toInt());
        preview.minimized = object["minimized"_L1].toBool();
        if (!preview.id.isEmpty() && !preview.appId.isEmpty() && preview.geometry.isValid()) {
            m_previews.append(preview);
        }
    }
}

void PreviewStore::scheduleSave()
{
    if (!m_saveTimer.isActive()) {
        m_saveTimer.start();
    }
}

void PreviewStore::save()
{
    m_saveTimer.stop();
    QJsonArray previews;
    for (const Preview &preview : std::as_const(m_previews)) {
        previews.append(QJsonObject{
            {"id"_L1, preview.id},
            {"appId"_L1, preview.appId},
            {"appName"_L1, preview.appName},
            {"title"_L1, preview.title},
            {"screen"_L1, preview.screen},
            {"x"_L1, preview.geometry.x()},
            {"y"_L1, preview.geometry.y()},
            {"width"_L1, preview.geometry.width()},
            {"height"_L1, preview.geometry.height()},
            {"minimized"_L1, preview.minimized},
        });
    }
    const QJsonObject root{{"version"_L1, 1}, {"hidden"_L1, m_hidden}, {"previews"_L1, previews}};

    QDir().mkpath(QFileInfo(m_path).path());
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly)) {
        qWarning("Cannot save %s: %s", qPrintable(m_path), qPrintable(file.errorString()));
        return;
    }
    file.setPermissions(QFile::ReadOwner | QFile::WriteOwner); // window titles can be private
    file.write(QJsonDocument(root).toJson());
    if (!file.commit()) {
        qWarning("Cannot save %s: %s", qPrintable(m_path), qPrintable(file.errorString()));
    }
}
