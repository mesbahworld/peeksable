#pragma once

#include <QAbstractListModel>
#include <QPointer>
#include <QRect>
#include <QSet>
#include <QTimer>
#include <QVariant>
#include <qqmlregistration.h>

/**
 * The list of previews the user has set up, and which running window each one shows.
 *
 * Window ids do not survive a restart of the source application, so a preview remembers the
 * application id and last title instead, and is bound to a matching window when one is running.
 * A preview without a window stays in the list and waits.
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
    };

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
    Q_INVOKABLE void addWindow(const QString &windowId, const QString &screenName, const QSize &screenSize);
    Q_INVOKABLE void removeWindow(const QString &windowId);
    Q_INVOKABLE void remove(const QString &previewId);
    Q_INVOKABLE void setGeometry(const QString &previewId, const QString &screenName, const QRect &geometry);
    Q_INVOKABLE void setMinimized(const QString &previewId, bool minimized);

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
        // Not saved:
        QString windowId;
        QVariant icon;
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
    QRect defaultGeometry(const SourceWindow &window, const QString &screenName, const QSize &screenSize) const;

    QString m_path;
    QList<Preview> m_previews;
    QPointer<QAbstractItemModel> m_windows;
    QSet<QString> m_lastSeen;
    QTimer m_saveTimer;
    QTimer m_rematchTimer;
    bool m_hidden = false;
};
