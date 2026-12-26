#pragma once

#include "arranger.h"

#include <QAbstractListModel>
#include <QPointer>
#include <QRect>
#include <QSet>
#include <QTimer>
#include <QVariant>
#include <qqmlregistration.h>

#include <optional>

/**
 * The list of previews the user has set up, and which running window each one shows.
 *
 * Window ids do not survive a restart of the source application, so a preview remembers the
 * application id and last title instead, and is bound to a matching window when one is running.
 * A preview without a window stays in the list and waits.
 *
 * The order of the list is the stacking order: the first preview is in front.
 */
class PreviewStore : public QAbstractListModel
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Previews)
    QML_SINGLETON
    /// Running windows; any model with TaskManager::TasksModel's role names.
    Q_PROPERTY(QAbstractItemModel *windows READ windows WRITE setWindows NOTIFY windowsChanged)
    /// Ids of the windows that currently have a preview.
    Q_PROPERTY(QStringList boundWindows READ boundWindows NOTIFY boundWindowsChanged)
    /// Hides every preview without forgetting it.
    Q_PROPERTY(bool hidden READ hidden WRITE setHidden NOTIFY hiddenChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    /// Width and height of a minimized preview.
    Q_PROPERTY(int iconSize MEMBER IconSize CONSTANT)

public:
    enum Role {
        PreviewIdRole = Qt::UserRole + 1,
        WindowIdRole,
        AppNameRole,
        SourceTitleRole,
        SourceIconRole,
        GeometryRole,
        ScreenNameRole,
        MinimizedRole,
        IconPositionRole,
    };
    static constexpr int IconSize = 48;

    explicit PreviewStore(QObject *parent = nullptr);
    PreviewStore(const QString &path, QObject *parent);
    ~PreviewStore() override;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QAbstractItemModel *windows() const;
    void setWindows(QAbstractItemModel *windows);
    QStringList boundWindows() const;
    bool hidden() const;
    void setHidden(bool hidden);
    int count() const;

    /// Shows a preview of the window, reusing a waiting preview of the same application if any.
    /// @p area is the part of the screen that is free for it.
    Q_INVOKABLE void addWindow(const QString &windowId, const QString &screenName, const QRect &area);
    Q_INVOKABLE void removeWindow(const QString &windowId);
    Q_INVOKABLE void remove(const QString &previewId);
    Q_INVOKABLE void setGeometry(const QString &previewId, const QString &screenName, const QRect &geometry);
    Q_INVOKABLE void setMinimized(const QString &previewId, bool minimized);
    Q_INVOKABLE void setAllMinimized(bool minimized);
    /// A minimized preview has a position of its own; until it is set, that is the preview's corner.
    Q_INVOKABLE void setIconPosition(const QString &previewId, const QString &screenName, const QPoint &position);
    /// Changes which preview is in front of which.
    Q_INVOKABLE void move(int from, int to);
    /// Arranges the visible previews of one screen. Minimized ones get a line of their own at the edge.
    Q_INVOKABLE void arrange(Arranger::Layout layout, const QString &screenName, const QRect &area);

    /// How alike two window titles are: 0 (nothing shared) to 1 (same words), 2 if identical.
    static double titleSimilarity(const QString &a, const QString &b);

    /// Matches previews to running windows now instead of after the usual short delay.
    void rematch();
    void save();

Q_SIGNALS:
    void windowsChanged();
    void boundWindowsChanged();
    void hiddenChanged();
    void countChanged();

private:
    struct Preview {
        QString id;
        QString appId;
        QString appName;
        QString title;
        QString screen;
        QRect geometry;
        bool minimized = false;
        std::optional<QPoint> icon;
        // Not saved:
        QString windowId;
        QVariant sourceIcon;
        QSet<QString> ignored; // windows that were already open when the source window closed
    };
    struct SourceWindow {
        QString id;
        QString appId;
        QString appName;
        QString title;
        QVariant icon;
        QRect geometry;
    };

    void load();
    void scheduleSave();
    void scheduleRematch();
    QList<SourceWindow> readWindows() const;
    void bind(int row, const SourceWindow &window);
    void removeRow(int row);
    int rowOf(const QString &previewId) const;
    QRect defaultGeometry(const SourceWindow &window, const QString &screenName, const QRect &area) const;

    QString m_path;
    QList<Preview> m_previews;
    QPointer<QAbstractItemModel> m_windows;
    QSet<QString> m_lastSeen;
    QTimer m_saveTimer;
    QTimer m_rematchTimer;
    bool m_hidden = false;
};
