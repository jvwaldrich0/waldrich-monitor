// SPDX-License-Identifier: GPL-3.0-or-later
#include "machine.h"
#include "apps.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <cmath>
#include <csignal>
#include <dirent.h>
#include <fcntl.h>
#include <pwd.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/syscall.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace
{
struct Stat {
    QByteArray comm;
    char state = '?';
    int parent = 0, nice = 0, threads = 0;
    quint64 ticks = 0, start = 0;
    bool kernel = false;
};

bool parse(const QByteArray &text, Stat *stat)
{
    // the name can have spaces and parentheses
    const qsizetype open = text.indexOf('('), close = text.lastIndexOf(')');
    if (open < 0 || close < open)
        return false;
    const QList<QByteArray> f = text.mid(close + 2).split(' ');
    if (f.size() < 20)
        return false;
    stat->comm = text.mid(open + 1, close - open - 1);
    stat->state = f[0].isEmpty() ? '?' : f[0][0];
    stat->parent = f[1].toInt();
    stat->kernel = f[6].toUInt() & 0x00200000; // PF_KTHREAD
    stat->ticks = f[11].toULongLong() + f[12].toULongLong();
    stat->nice = f[16].toInt();
    stat->threads = f[17].toInt();
    stat->start = f[19].toULongLong();
    return true;
}

// The value of a line as "MemTotal:   123 kB"
qint64 value(const QByteArray &text, const char *name)
{
    qsizetype at = text.startsWith(name) ? 0 : text.indexOf('\n' + QByteArray(name));
    if (at < 0)
        return -1;
    at = text.indexOf(':', at) + 1;
    return text.mid(at, text.indexOf('\n', at) - at).simplified().split(' ').first().toLongLong();
}

double rate(quint64 before, quint64 after, double seconds)
{
    return seconds > 0 && after > before ? (after - before) / seconds : 0;
}

QStringList list(const QByteArray &path)
{
    return QDir(QString::fromLocal8Bit(path)).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
}
}

qint64 Machine::now() const
{
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000LL + t.tv_nsec / 1000000;
}

uint Machine::me() const
{
    return getuid();
}

int Machine::cores() const
{
    return qMax(1L, sysconf(_SC_NPROCESSORS_ONLN));
}

QString Machine::user(uint uid) const
{
    const passwd *it = getpwuid(uid);
    return it ? QString::fromLocal8Bit(it->pw_name) : QString::number(uid);
}

bool Machine::space(const QString &path, qint64 *total, qint64 *available) const
{
    struct statvfs s;
    if (statvfs(path.toLocal8Bit().constData(), &s) != 0 || s.f_blocks == 0)
        return false;
    *total = qint64(s.f_blocks) * s.f_frsize;
    *available = qint64(s.f_bavail) * s.f_frsize;
    return true;
}

int Machine::signal(int pid, quint64 start, int signal)
{
    if (pid <= 1)
        return EPERM;
    const int fd = syscall(SYS_pidfd_open, pid, 0);
    if (fd < 0)
        return errno;
    // The descriptor holds the process, so what is read now is of the one that gets the signal.
    Stat stat;
    int result = ESRCH;
    if (parse(Reader::file("/proc/" + QByteArray::number(pid) + "/stat"), &stat) && stat.start == start)
        result = syscall(SYS_pidfd_send_signal, fd, signal, nullptr, 0) == 0 ? 0 : errno;
    close(fd);
    return result;
}

Reader::Reader(Machine *machine)
    : m_machine(machine)
{
}

QByteArray Reader::file(const QByteArray &path)
{
    const int fd = open(path.constData(), O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0)
        return {};
    QByteArray out;
    char buffer[8192];
    ssize_t n;
    while ((n = ::read(fd, buffer, sizeof buffer)) > 0)
        out.append(buffer, n);
    close(fd);
    return out;
}

void Reader::rest()
{
    m_machine->rest();
    m_last = m_lastProcs = 0;
    m_cores.clear();
    m_links.clear();
    m_drives.clear();
    m_sleep.clear();
    m_known.clear();
}

void Reader::read(bool withProcs, bool quiet)
{
    m_machine->refresh();
    const qint64 time = m_machine->now();
    Snapshot out;
    out.seconds = m_last ? (time - m_last) / 1000.0 : 0;
    m_last = time;
    cpu(out.now);
    memory(out.now);
    network(out.now, out.seconds);
    disks(out.now, out.seconds);
    if (!quiet) {
        if (m_round++ % 2 == 0 || m_heat.isEmpty())
            temperatures(out.now);
        out.now[u"heat"_s] = m_heat;
    }
    graphics(out.now, out.seconds);
    out.now[u"uptime"_s] = at("/proc/uptime").split('.').first().toLongLong();
    if (withProcs) {
        out.procs = processes(m_lastProcs ? (time - m_lastProcs) / 1000.0 : 0);
        out.hasProcs = true;
        m_lastProcs = time;
    }
    if (!quiet)
        Q_EMIT done(out);
}

void Reader::cpu(QVariantMap &now)
{
    QList<std::pair<quint64, quint64>> cores;
    for (const QByteArray &line : at("/proc/stat").split('\n')) {
        if (!line.startsWith("cpu"))
            break;
        const QList<QByteArray> f = line.simplified().split(' ');
        quint64 total = 0;
        for (int i = 1; i < qMin(9, f.size()); ++i) // the time of guests is already in the first one
            total += f[i].toULongLong();
        cores.append({total - f.value(4).toULongLong() - f.value(5).toULongLong(), total});
    }
    QVariantList use;
    for (int i = 0; i < cores.size(); ++i) {
        const auto before = m_cores.size() == cores.size() ? m_cores[i] : cores[i];
        const double span = double(cores[i].second) - double(before.second), busy = double(cores[i].first) - double(before.first);
        use.append(span > 0 ? qBound(0.0, 100 * busy / span, 100.0) : 0.0);
    }
    m_cores = cores;
    now[u"cpu"_s] = use.isEmpty() ? 0.0 : use.takeFirst();
    now[u"cores"_s] = use;
    if (m_cpuName.isEmpty()) {
        const QByteArray info = at("/proc/cpuinfo");
        const qsizetype from = info.indexOf("model name"), colon = info.indexOf(':', from);
        if (from >= 0)
            m_cpuName = QString::fromUtf8(info.mid(colon + 1, info.indexOf('\n', colon) - colon - 1)).remove(u"(R)"_s).remove(u"(TM)"_s).remove(u" CPU"_s).section(u" @"_s, 0, 0).simplified();
    }
    now[u"cpuName"_s] = m_cpuName;
    now[u"load"_s] = at("/proc/loadavg").split(' ').first().toDouble();
    double fastest = 0;
    for (int i = 0; i < use.size(); ++i)
        fastest = qMax(fastest, file(m_machine->root + "/sys/devices/system/cpu/cpu" + QByteArray::number(i) + "/cpufreq/scaling_cur_freq").trimmed().toDouble());
    now[u"clock"_s] = fastest / 1e6; // GHz
}

void Reader::memory(QVariantMap &now)
{
    const QByteArray text = at("/proc/meminfo");
    const auto bytes = [&](const char *name) { return qMax(0LL, value(text, name)) * 1024; };
    now[u"memoryTotal"_s] = bytes("MemTotal");
    now[u"memoryUsed"_s] = bytes("MemTotal") - bytes("MemAvailable");
    now[u"memoryCache"_s] = bytes("Cached") + bytes("Buffers") + bytes("SReclaimable") - bytes("Shmem");
    now[u"swapTotal"_s] = bytes("SwapTotal");
    now[u"swapUsed"_s] = bytes("SwapTotal") - bytes("SwapFree");
}

void Reader::network(QVariantMap &now, double seconds)
{
    struct Link {
        QString name;
        quint64 in, out;
        bool real;
    };
    QList<Link> links;
    bool any = false;
    for (const QByteArray &line : at("/proc/net/dev").split('\n').mid(2)) {
        const qsizetype colon = line.indexOf(':');
        const QByteArray name = line.left(colon).trimmed();
        if (colon < 0 || name == "lo")
            continue;
        const QList<QByteArray> f = line.mid(colon + 1).simplified().split(' ');
        // What goes through a bridge, a container or a VPN goes through a card too: count it once.
        const bool real = access((m_machine->root + "/sys/class/net/" + name + "/device").constData(), F_OK) == 0;
        any |= real;
        links.append({QString::fromUtf8(name), f.value(0).toULongLong(), f.value(8).toULongLong(), real});
    }
    double down = 0, up = 0;
    quint64 in = 0, out = 0;
    QHash<QString, std::pair<quint64, quint64>> next;
    for (const Link &link : std::as_const(links)) {
        if (any && !link.real)
            continue;
        const auto before = m_links.value(link.name, {link.in, link.out});
        down += rate(before.first, link.in, seconds);
        up += rate(before.second, link.out, seconds);
        in += link.in;
        out += link.out;
        next.insert(link.name, {link.in, link.out});
    }
    m_links = next;
    now[u"down"_s] = down;
    now[u"up"_s] = up;
    now[u"received"_s] = in;
    now[u"sent"_s] = out;
}

void Reader::disks(QVariantMap &now, double seconds)
{
    double reading = 0, writing = 0;
    QHash<QString, std::pair<quint64, quint64>> next;
    for (const QByteArray &line : at("/proc/diskstats").split('\n')) {
        const QList<QByteArray> f = line.simplified().split(' ');
        if (f.size() < 10 || access((m_machine->root + "/sys/block/" + f[2] + "/device").constData(), F_OK) != 0)
            continue; // a partition, or something that is kept in another disk
        const QString name = QString::fromUtf8(f[2]);
        const std::pair<quint64, quint64> sum{f[5].toULongLong() * 512, f[9].toULongLong() * 512};
        const auto before = m_drives.value(name, sum);
        reading += rate(before.first, sum.first, seconds);
        writing += rate(before.second, sum.second, seconds);
        next.insert(name, sum);
    }
    m_drives = next;
    now[u"reading"_s] = reading;
    now[u"writing"_s] = writing;

    QVariantList all;
    QSet<QByteArray> seen; // the same one can be in many places
    for (const QByteArray &line : at("/proc/self/mounts").split('\n')) {
        const QList<QByteArray> f = line.split(' ');
        // Only disks of this computer: asking a server that doesn't answer would hang.
        if (f.size() < 3 || !f[0].startsWith("/dev/") || f[2].startsWith("fuse") || f[2] == "squashfs" || f[2] == "iso9660" || seen.contains(f[0]))
            continue;
        QByteArray path = f[1];
        path.replace("\\040", " ").replace("\\011", "\t").replace("\\134", "\\");
        const QString place = QString::fromLocal8Bit(path);
        if (place.startsWith(u"/boot"_s) || place.startsWith(u"/efi"_s) || place.startsWith(u"/var/lib/"_s))
            continue;
        qint64 total = 0, available = 0;
        if (!m_machine->space(place, &total, &available))
            continue;
        seen.insert(f[0]);
        all.append(QVariantMap{{u"path"_s, place}, {u"total"_s, total}, {u"available"_s, available}});
    }
    now[u"disks"_s] = all;
}

void Reader::findSensors()
{
    // Only the chips of parts that people know, and one reading of each: the ones of the board repeat
    // these and can take 60 ms.
    m_searched = true;
    const QByteArray base = m_machine->root + "/sys/class/hwmon/";
    int disk = 0;
    for (const QString &dir : list(base)) {
        const QByteArray at = base + dir.toLocal8Bit() + '/', chip = file(at + "name").trimmed();
        const bool cpu = chip == "coretemp" || chip == "k10temp" || chip == "zenpower" || chip == "cpu_thermal";
        QString kind = cpu ? u"cpu"_s : chip == "nvme" || chip == "drivetemp" ? u"disk"_s : chip.startsWith("iwlwifi") || chip.startsWith("mt7") || chip.startsWith("ath") ? u"wifi"_s : chip == "jc42" || chip == "spd5118" ? u"memory"_s : QString();
        if (kind.isEmpty() || (kind != u"disk"_s && std::ranges::any_of(m_sensors, [&](const Sensor &s) { return s.kind == kind; })))
            continue;
        if (file(at + "temp1_input").trimmed().toDouble() <= 0)
            continue; // it doesn't answer
        double limit = file(at + "temp1_crit").trimmed().toDouble() / 1000;
        if (limit < 40 || limit > 130)
            limit = kind == u"cpu"_s ? 100 : 85;
        m_sensors.append({at + "temp1_input", kind, kind == u"disk"_s && ++disk > 1 ? QString::number(disk) : QString(), limit});
    }
    std::ranges::stable_sort(m_sensors, {}, [](const Sensor &s) { return QStringList{u"cpu"_s, u"disk"_s, u"memory"_s, u"wifi"_s}.indexOf(s.kind); });
}

void Reader::temperatures(QVariantMap &)
{
    if (!m_searched)
        findSensors();
    m_heat.clear();
    for (const Sensor &sensor : std::as_const(m_sensors)) {
        const double value = file(sensor.path).trimmed().toDouble() / 1000;
        if (value > 0 && value < 200)
            m_heat.append(QVariantMap{{u"kind"_s, sensor.kind}, {u"name"_s, sensor.name}, {u"value"_s, value}, {u"limit"_s, sensor.limit}});
    }
}

void Reader::graphics(QVariantMap &now, double seconds)
{
    QVariantList cards = m_machine->nvidia();
    const QByteArray base = m_machine->root + "/sys/class/drm/";
    for (const QString &dir : list(base)) {
        if (!dir.startsWith(u"card"_s) || dir.contains(u'-'))
            continue;
        const QByteArray at = base + dir.toLocal8Bit(), vendor = file(at + "/device/vendor").trimmed();
        if (vendor == "0x1002") {
            if (file(at + "/device/power/runtime_status").trimmed() == "suspended") { // asking would wake it
                cards.append(QVariantMap{{u"name"_s, u"AMD Radeon"_s}, {u"asleep"_s, true}});
                continue;
            }
            const QByteArray use = file(at + "/device/gpu_busy_percent").trimmed();
            if (use.isEmpty())
                continue;
            QVariantMap card{{u"name"_s, u"AMD Radeon"_s}, {u"use"_s, use.toDouble()}, {u"memoryUsed"_s, file(at + "/device/mem_info_vram_used").trimmed().toLongLong()}, {u"memoryTotal"_s, file(at + "/device/mem_info_vram_total").trimmed().toLongLong()}};
            for (const QString &sensor : list(at + "/device/hwmon"))
                card[u"heat"_s] = file(at + "/device/hwmon/" + sensor.toLocal8Bit() + "/temp1_input").trimmed().toDouble() / 1000;
            cards.append(card);
        } else if (vendor == "0x8086") {
            // Without root, Intel only tells how long its card slept. The rest of the time is close to its use.
            QByteArray slept = file(at + "/gt/gt0/rc6_residency_ms").trimmed();
            if (slept.isEmpty())
                slept = file(at + "/device/tile0/gt0/gtidle/idle_residency_ms").trimmed();
            if (slept.isEmpty())
                continue;
            const qint64 time = slept.toLongLong(), before = m_sleep.value(dir, time);
            const double use = m_sleep.contains(dir) && seconds > 0 ? qBound(0.0, 100 - (time - before) / seconds / 10, 100.0) : 0;
            m_sleep.insert(dir, time);
            cards.append(QVariantMap{{u"name"_s, u"Intel Graphics"_s}, {u"use"_s, use}, {u"estimated"_s, true}});
        }
    }
    now[u"gpus"_s] = cards;
}

QList<Proc> Reader::processes(double seconds)
{
    static const long page = sysconf(_SC_PAGESIZE), hz = sysconf(_SC_CLK_TCK);
    static int round = 0;
    ++round;
    const double whole = seconds * hz * m_machine->cores() / 100;
    const uint me = m_machine->me();
    QList<Proc> out;
    out.reserve(m_known.size() + 16);
    DIR *dir = opendir((m_machine->root + "/proc").constData());
    if (!dir)
        return out;
    while (const dirent *entry = readdir(dir)) {
        const int pid = atoi(entry->d_name);
        if (pid <= 0)
            continue;
        const QByteArray at = m_machine->root + "/proc/" + entry->d_name;
        Stat stat;
        if (!parse(file(at + "/stat"), &stat))
            continue; // it ended meanwhile
        Known &known = m_known[pid];
        const bool other = known.proc.start != stat.start || known.proc.pid != pid;
        if (other)
            known = {};
        Proc &p = known.proc;
        // A process becomes another program, and systemd moves it to its group, right after it starts.
        if (known.seen < 3 || known.comm != stat.comm) {
            ++known.seen;
            known.comm = stat.comm;
            p.pid = pid;
            p.start = stat.start;
            p.kernel = stat.kernel;
            struct ::stat owner;
            p.uid = ::stat(at.constData(), &owner) == 0 ? owner.st_uid : 0;
            p.uid = m_machine->root.isEmpty() ? p.uid : uint(value(file(at + "/status"), "Uid"));
            p.user = m_machine->user(p.uid);
            p.mine = p.uid == me;
            QByteArray line = file(at + "/cmdline");
            const QByteArray first = line.left(line.indexOf('\0') < 0 ? line.size() : line.indexOf('\0'));
            line.replace('\0', ' ');
            p.command = QString::fromLocal8Bit(line.trimmed());
            // the kernel cuts names at 15 letters
            const QByteArray base = first.mid(first.lastIndexOf('/') + 1);
            p.name = QString::fromLocal8Bit(stat.comm.size() == 15 && base.startsWith(stat.comm) ? base.split(' ').first() : stat.comm);
            p.app = p.kernel ? u"system"_s : Apps::idOf(file(at + "/cgroup"), p.mine);
        }
        p.parent = stat.parent;
        p.state = stat.state;
        p.nice = stat.nice;
        p.threads = stat.threads;
        p.cpu = !other && whole > 0 && stat.ticks > known.ticks ? qMin(100.0, (stat.ticks - known.ticks) / whole) : 0;
        known.ticks = stat.ticks;
        if (!p.kernel) {
            const QList<QByteArray> m = file(at + "/statm").split(' ');
            p.resident = m.value(1).toLongLong() * page;
            p.shared = m.value(2).toLongLong() * page;
            p.memory = qMax(0LL, p.resident - p.shared);
            if (p.mine) {
                const QByteArray io = file(at + "/io");
                const qint64 read = value(io, "read_bytes"), written = value(io, "write_bytes");
                p.reading = !other && p.read >= 0 ? rate(p.read, read, seconds) : 0;
                p.writing = !other && p.written >= 0 ? rate(p.written, written, seconds) : 0;
                p.read = read;
                p.written = written;
            }
        }
        known.round = round;
        out.append(p);
    }
    closedir(dir);
    m_known.removeIf([](const auto &it) { return it->round != round; });
    return out;
}
