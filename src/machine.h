// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QVariantMap>
#include <memory>

struct Proc {
    int pid = 0, parent = 0;
    quint64 start = 0; // in ticks since the boot: with the pid, it tells a process from a later one
    uint uid = 0;
    QString user, name, command, app; // app is the id of its group, see apps.h
    char state = '?';
    int threads = 0, nice = 0;
    bool kernel = false, mine = false;
    double cpu = 0; // of the whole computer, 0 to 100
    qint64 memory = 0, resident = 0, shared = 0; // memory is what is only its own
    qint64 read = -1, written = -1; // since it started, -1 when it can't be known
    double reading = 0, writing = 0; // per second
    QString key() const { return QStringLiteral("%1:%2").arg(pid).arg(start); }
};

struct Snapshot {
    QVariantMap now;
    QList<Proc> procs;
    bool hasProcs = false;
    double seconds = 0; // since the last one
};
Q_DECLARE_METATYPE(Snapshot)

// Where the numbers come from. The tests have one of their own.
class Machine
{
public:
    explicit Machine(const QByteArray &root = {})
        : root(root)
    {
    }
    virtual ~Machine() = default;
    virtual void refresh() { }
    virtual qint64 now() const; // milliseconds
    virtual uint me() const;
    virtual int cores() const;
    virtual QString user(uint uid) const;
    virtual bool space(const QString &path, qint64 *total, qint64 *available) const;
    virtual QVariantList nvidia(); // a map for each card, see gpu.cpp
    virtual void rest(); // nobody looks: let go of what is held
    // Sends a signal to that very process, never to another one that got its number. 0, or why not
    virtual int signal(int pid, quint64 start, int signal);
    QByteArray root; // before /proc and /sys
private:
    int m_idle = 0; // times in a row that the card had nothing to do
    qint64 m_quietUntil = 0;
    QVariantList m_cards; // the last answer
};

// Reads the computer when it is told to. It lives in a thread of its own: some sensors take long.
class Reader : public QObject
{
    Q_OBJECT
public:
    explicit Reader(Machine *machine);
    static QByteArray file(const QByteArray &path);

public Q_SLOTS:
    void read(bool withProcs, bool quiet); // quiet: only to have something to compare with
    void rest();

Q_SIGNALS:
    void done(const Snapshot &snapshot);

private:
    struct Known {
        Proc proc;
        QByteArray comm;
        quint64 ticks = 0;
        int seen = 0;
        int round = 0;
    };
    struct Sensor {
        QByteArray path;
        QString kind, name;
        double limit;
    };
    void cpu(QVariantMap &now);
    void memory(QVariantMap &now);
    void network(QVariantMap &now, double seconds);
    void disks(QVariantMap &now, double seconds);
    void temperatures(QVariantMap &now);
    void graphics(QVariantMap &now, double seconds);
    QList<Proc> processes(double seconds);
    void findSensors();
    QByteArray at(const char *path) const { return file(m_machine->root + path); }

    Machine *m_machine;
    qint64 m_last = 0, m_lastProcs = 0;
    int m_round = 0;
    QList<std::pair<quint64, quint64>> m_cores; // busy, total; the first one is all of them
    QHash<QString, std::pair<quint64, quint64>> m_links, m_drives; // in, out
    QHash<QString, qint64> m_sleep; // of each Intel card
    QHash<int, Known> m_known;
    QList<Sensor> m_sensors;
    bool m_searched = false;
    QVariantList m_heat;
    QString m_cpuName;
};
