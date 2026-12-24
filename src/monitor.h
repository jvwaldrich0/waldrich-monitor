// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "machine.h"

#include <QThread>
#include <QTimer>
#include <QVariantList>
#include <QtQmlIntegration/qqmlintegration.h>

struct App {
    QString id;
    QList<int> members; // places in the list of processes
    double cpu = 0;
    qint64 memory = 0;
    double reading = 0, writing = 0;
    bool closed() const { return id == QLatin1String("session") || id == QLatin1String("system"); } // not something to end at once
};

// The last minute of the computer, and what runs in it. It only reads while somebody looks.
class Monitor : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("made by main")
    Q_PROPERTY(QVariantMap now READ now NOTIFY sampled)
    Q_PROPERTY(QVariantMap past READ past NOTIFY sampled) // lists of the last numbers, NaN where nobody looked
    Q_PROPERTY(bool ready READ ready NOTIFY sampled)
    Q_PROPERTY(QVariantList top READ top NOTIFY processed) // the apps that use the most
    Q_PROPERTY(QVariantMap counts READ counts NOTIFY processed)
    Q_PROPERTY(bool watched READ watched WRITE setWatched NOTIFY watchedChanged)
    Q_PROPERTY(int interval READ interval WRITE setInterval NOTIFY intervalChanged) // seconds
    Q_PROPERTY(int span READ span CONSTANT)

public:
    static constexpr int Span = 60; // how many numbers are kept
    explicit Monitor(std::unique_ptr<Machine> machine, bool threaded = true, QObject *parent = nullptr);
    ~Monitor() override;

    QVariantMap now() const { return m_now; }
    QVariantMap past() const;
    bool ready() const { return !m_now.isEmpty(); }
    QVariantList top() const;
    QVariantMap counts() const;
    bool watched() const { return m_watched; }
    void setWatched(bool watched);
    int interval() const { return m_interval; }
    void setInterval(int seconds);
    int span() const { return Span; }
    const QList<Proc> &procs() const { return m_procs; }
    const QList<App> &apps() const { return m_apps; }

    // Everything about a line of the list, by its key: "pid:start" or the id of an app. Empty when it ended
    Q_INVOKABLE QVariantMap info(const QString &key) const;
    // Asks a process, or all of an app, to end. Force doesn't ask. Says what went wrong
    Q_INVOKABLE QString end(const QString &key, bool force);
    static bool vital(const QString &name); // the session ends without it

public Q_SLOTS:
    void step(); // one reading, now

Q_SIGNALS:
    void sampled();
    void processed();
    void watchedChanged();
    void intervalChanged();
    void ended(const QString &name);
    void stubborn(const QString &key, const QString &name); // it was asked to end, and goes on

private:
    struct Track {
        QList<float> cpu, memory;
        bool alive = true;
    };
    struct Asked {
        QString key, name;
        QList<std::pair<int, quint64>> who;
        qint64 since;
        mutable bool told = false;
    };
    void take(const Snapshot &snapshot);
    void group();
    void follow();
    void read(bool withProcs, bool quiet);
    int find(const QString &key) const; // in the processes

    std::unique_ptr<Machine> m_machine;
    Reader *m_reader;
    QThread m_thread;
    QTimer m_timer;
    QVariantMap m_now;
    QHash<QString, QList<qreal>> m_past;
    QHash<QString, Track> m_tracks;
    QList<Proc> m_procs;
    QList<App> m_apps;
    QList<Asked> m_asked;
    qint64 m_left = 0; // when nobody looked anymore
    int m_interval = 1, m_round = 0;
    bool m_watched = false, m_busy = false;
};
