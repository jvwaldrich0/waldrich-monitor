// SPDX-License-Identifier: GPL-3.0-or-later
#include "monitor.h"
#include "apps.h"

#include <algorithm>
#include <QDateTime>
#include <QSettings>
#include <cerrno>
#include <csignal>
#include <limits>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace
{
template<typename T>
void push(QList<T> &list, T value)
{
    if (list.size() >= Monitor::Span)
        list.removeFirst();
    list.append(value);
}

const QStringList kKept{u"cpu"_s, u"memoryUsed"_s, u"down"_s, u"up"_s, u"reading"_s, u"writing"_s};
}

Monitor::Monitor(std::unique_ptr<Machine> machine, bool threaded, QObject *parent)
    : QObject(parent)
    , m_machine(std::move(machine))
    , m_reader(new Reader(m_machine.get()))
    , m_interval(qBound(1, QSettings().value(u"interval"_s, 1).toInt(), 10))
{
    qRegisterMetaType<Snapshot>();
    connect(m_reader, &Reader::done, this, &Monitor::take);
    connect(&m_timer, &QTimer::timeout, this, &Monitor::step);
    m_timer.setInterval(m_interval * 1000);
    if (threaded) {
        m_reader->moveToThread(&m_thread);
        m_thread.start(QThread::LowPriority);
    }
}

Monitor::~Monitor()
{
    m_thread.quit();
    m_thread.wait();
    delete m_reader;
}

void Monitor::read(bool withProcs, bool quiet)
{
    // directly without a thread
    QMetaObject::invokeMethod(m_reader, [reader = m_reader, withProcs, quiet] { reader->read(withProcs, quiet); });
}

void Monitor::step()
{
    if (m_busy) // a sensor takes its time: don't pile up
        return;
    m_busy = true;
    read(m_round++ % 2 == 0, false);
}

void Monitor::setWatched(bool watched)
{
    if (watched == m_watched)
        return;
    m_watched = watched;
    if (watched) {
        // What happened meanwhile isn't known: leave a hole as long as the wait.
        if (m_left) {
            const qint64 missed = qMin<qint64>(Span, (m_machine->now() - m_left) / 1000 / m_interval);
            for (auto &list : m_past)
                for (int i = 0; i < missed; ++i)
                    push(list, std::numeric_limits<qreal>::quiet_NaN());
            for (auto &track : m_tracks)
                for (int i = 0; i < missed / 2; ++i) {
                    push(track.cpu, std::numeric_limits<float>::quiet_NaN());
                    push(track.memory, std::numeric_limits<float>::quiet_NaN());
                }
        }
        // Use is a difference: read twice to have the first number soon.
        m_round = 0;
        read(true, true);
        QTimer::singleShot(300, this, [this] {
            if (m_watched) {
                step();
                m_timer.start();
            }
        });
    } else {
        m_left = m_machine->now();
        m_timer.stop();
        QMetaObject::invokeMethod(m_reader, &Reader::rest);
    }
    Q_EMIT watchedChanged();
}

void Monitor::setInterval(int seconds)
{
    if (seconds == m_interval || seconds < 1)
        return;
    m_interval = seconds;
    m_timer.setInterval(seconds * 1000);
    QSettings().setValue(u"interval"_s, seconds);
    m_past.clear(); // the line of the time would lie
    m_tracks.clear();
    Q_EMIT intervalChanged();
    Q_EMIT sampled();
}

void Monitor::take(const Snapshot &snapshot)
{
    m_busy = false;
    if (snapshot.seconds <= 0) // the first one has nothing to compare with
        return;
    m_now = snapshot.now;
    for (const QString &name : kKept)
        push(m_past[name], m_now.value(name).toDouble());
    const QVariantList cards = m_now.value(u"gpus"_s).toList();
    for (int i = 0; i < cards.size(); ++i)
        push(m_past[u"gpu%1"_s.arg(i)], cards[i].toMap().value(u"use"_s).toDouble());
    if (snapshot.hasProcs) {
        m_procs = snapshot.procs;
        group();
        follow();
    }
    Q_EMIT sampled();
    if (snapshot.hasProcs)
        Q_EMIT processed();
}

void Monitor::group()
{
    QHash<QString, int> places;
    m_apps.clear();
    for (int i = 0; i < m_procs.size(); ++i) {
        const Proc &p = m_procs[i];
        auto place = places.constFind(p.app);
        if (place == places.constEnd()) {
            place = places.insert(p.app, m_apps.size());
            m_apps.emplaceBack();
            m_apps.last().id = p.app;
        }
        App &app = m_apps[*place];
        app.members.append(i);
        app.cpu += p.cpu;
        app.memory += p.memory;
        app.reading += p.reading;
        app.writing += p.writing;
    }
    for (Track &track : m_tracks)
        track.alive = false;
    const auto keep = [&](const QString &key, double cpu, qint64 memory) {
        Track &track = m_tracks[key];
        track.alive = true;
        push(track.cpu, float(cpu));
        push(track.memory, float(memory));
    };
    for (const Proc &p : std::as_const(m_procs))
        keep(p.key(), p.cpu, p.memory);
    for (const App &app : std::as_const(m_apps))
        keep(app.id, app.cpu, app.memory);
    m_tracks.removeIf([](const auto &it) { return !it->alive; });
}

void Monitor::follow()
{
    QHash<int, const Proc *> alive;
    for (const Proc &p : std::as_const(m_procs))
        alive.insert(p.pid, &p);
    const auto over = [&](const Asked &asked) {
        const bool goes = std::ranges::any_of(asked.who, [&](const auto &who) {
            const Proc *p = alive.value(who.first);
            return p && p->start == who.second && p->state != 'Z';
        });
        if (!goes) {
            Q_EMIT ended(asked.name);
            return true;
        }
        if (!asked.told && m_machine->now() - asked.since >= 4000) {
            asked.told = true;
            Q_EMIT stubborn(asked.key, asked.name);
        }
        return m_machine->now() - asked.since > 60000;
    };
    m_asked.removeIf(over);
}

QVariantMap Monitor::past() const
{
    QVariantMap out;
    for (auto it = m_past.cbegin(); it != m_past.cend(); ++it)
        out.insert(it.key(), QVariant::fromValue(*it));
    return out;
}

QVariantList Monitor::top() const
{
    QList<const App *> all;
    for (const App &app : m_apps)
        if (!app.closed())
            all.append(&app);
    // both count: an app that fills the memory is as much a reason as one that keeps the processor busy
    const double total = qMax(1.0, m_now.value(u"memoryTotal"_s).toDouble());
    const auto weight = [&](const App *app) { return app->cpu + 100 * app->memory / total; };
    std::ranges::sort(all, [&](const App *a, const App *b) { return weight(a) > weight(b); });
    QVariantList out;
    for (const App *app : all.mid(0, 5)) {
        const Apps::Face face = Apps::face(app->id);
        out.append(QVariantMap{{u"key"_s, app->id}, {u"name"_s, face.name}, {u"icon"_s, face.icon}, {u"cpu"_s, app->cpu}, {u"memory"_s, app->memory}});
    }
    return out;
}

QVariantMap Monitor::counts() const
{
    int threads = 0;
    for (const Proc &p : m_procs)
        threads += p.threads;
    return {{u"processes"_s, m_procs.size()}, {u"threads"_s, threads}};
}

int Monitor::find(const QString &key) const
{
    const int pid = key.section(u':', 0, 0).toInt();
    const quint64 start = key.section(u':', 1).toULongLong();
    for (int i = 0; i < m_procs.size(); ++i)
        if (m_procs[i].pid == pid && m_procs[i].start == start)
            return i;
    return -1;
}

QVariantMap Monitor::info(const QString &key) const
{
    QVariantMap out;
    const Track track = m_tracks.value(key);
    out[u"key"_s] = key;
    out[u"cpuPast"_s] = QVariant::fromValue(QList<qreal>(track.cpu.begin(), track.cpu.end()));
    out[u"memoryPast"_s] = QVariant::fromValue(QList<qreal>(track.memory.begin(), track.memory.end()));
    if (const int i = find(key); i >= 0) {
        const Proc &p = m_procs[i];
        const int above = [&] {
            for (int k = 0; k < m_procs.size(); ++k)
                if (m_procs[k].pid == p.parent)
                    return k;
            return -1;
        }();
        const Apps::Face face = Apps::face(p.app);
        static const long hz = sysconf(_SC_CLK_TCK);
        const qint64 age = m_now.value(u"uptime"_s).toLongLong() - qint64(p.start / hz);
        out.insert({{u"app"_s, false}, {u"name"_s, p.name}, {u"icon"_s, face.icon}, {u"of"_s, face.name}, {u"pid"_s, p.pid}, {u"parent"_s, above < 0 ? QString() : m_procs[above].name}, {u"parentKey"_s, above < 0 ? QString() : m_procs[above].key()}, {u"user"_s, p.user}, {u"state"_s, QString(QChar::fromLatin1(p.state))}, {u"threads"_s, p.threads}, {u"nice"_s, p.nice}, {u"command"_s, p.command}, {u"cpu"_s, p.cpu}, {u"memory"_s, p.memory}, {u"shared"_s, p.shared}, {u"read"_s, p.read}, {u"written"_s, p.written}, {u"disk"_s, p.reading + p.writing}, {u"age"_s, qMax<qint64>(0, age)}, {u"mine"_s, p.mine}, {u"kernel"_s, p.kernel}, {u"vital"_s, vital(p.name)}, {u"count"_s, 1}});
        return out;
    }
    for (const App &app : m_apps) {
        if (app.id != key)
            continue;
        const Apps::Face face = Apps::face(key);
        bool needed = false;
        for (int i : app.members)
            needed |= vital(m_procs[i].name);
        QList<int> parts = app.members;
        std::ranges::stable_sort(parts, [this](int a, int b) { return std::pair(m_procs[a].cpu, m_procs[a].memory) > std::pair(m_procs[b].cpu, m_procs[b].memory); });
        QVariantList busiest;
        for (int i : std::as_const(parts).first(qMin<qsizetype>(8, parts.size())))
            busiest << QVariantMap{{u"key"_s, m_procs[i].key()}, {u"name"_s, m_procs[i].name}, {u"cpu"_s, m_procs[i].cpu}};
        out.insert({{u"app"_s, true}, {u"name"_s, face.name}, {u"icon"_s, face.icon}, {u"cpu"_s, app.cpu}, {u"memory"_s, app.memory}, {u"disk"_s, app.reading + app.writing}, {u"count"_s, app.members.size()}, {u"busiest"_s, busiest}, {u"mine"_s, !app.closed()}, {u"vital"_s, needed}});
        return out;
    }
    return {};
}

bool Monitor::vital(const QString &name)
{
    static const QSet<QString> names{u"systemd"_s, u"dbus-broker"_s, u"dbus-broker-launch"_s, u"dbus-broker-lau"_s, u"dbus-daemon"_s, u"kwin_x11"_s, u"kwin_wayland"_s, u"kwin_wayland_wrapper"_s, u"kwin_wayland_wr"_s, u"plasmashell"_s, u"ksmserver"_s, u"plasma_session"_s, u"startplasma-x11"_s, u"startplasma-wayland"_s, u"startplasma-way"_s, u"Xorg"_s, u"Xwayland"_s};
    return names.contains(name);
}

QString Monitor::end(const QString &key, bool force)
{
    QList<int> who;
    QString name;
    if (const int i = find(key); i >= 0) {
        who = {i};
        name = m_procs[i].name;
    } else {
        for (const App &app : std::as_const(m_apps))
            if (app.id == key && !app.closed()) {
                who = app.members;
                name = Apps::face(key).name;
            }
    }
    if (who.isEmpty())
        return tr("It had already ended.");
    Asked asked{.key = key, .name = name, .who = {}, .since = m_machine->now()};
    int refused = 0;
    for (int i : std::as_const(who)) {
        const Proc &p = m_procs[i];
        const int error = p.mine ? m_machine->signal(p.pid, p.start, force ? SIGKILL : SIGTERM) : EPERM;
        if (error == 0)
            asked.who.append({p.pid, p.start});
        else if (error == EPERM)
            ++refused;
    }
    if (refused)
        return tr("The system doesn't let you end %1.").arg(name);
    if (asked.who.isEmpty())
        return tr("It had already ended.");
    m_asked.removeIf([&](const Asked &it) { return it.key == key; });
    asked.told = force; // there is nothing stronger to offer
    m_asked.append(asked);
    QTimer::singleShot(400, this, [this] { // to see it go
        if (m_watched && !m_busy) {
            m_round = 0;
            step();
        }
    });
    return {};
}
