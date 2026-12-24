// SPDX-License-Identifier: GPL-3.0-or-later
#include "sample.h"

#include <QDir>
#include <QFile>
#include <cerrno>
#include <cmath>
#include <csignal>
#include <unistd.h>

namespace
{
constexpr int Boot = 273600; // seconds that it had been on at the first reading
constexpr double Gib = 1024.0 * 1024 * 1024;

QByteArray n(double value)
{
    return QByteArray::number(qint64(value));
}

const struct {
    const char *id, *name, *pt, *es, *icon;
} kApps[] = {
    {"org.sample.Browser", "Web Browser", "Navegador", "Navegador web", "internet-web-browser"},
    {"org.sample.Editor", "Code Editor", "Editor de código", "Editor de código", "accessories-text-editor"},
    {"org.sample.Music", "Music", "Música", "Música", "multimedia-audio-player"},
    {"org.sample.Mail", "Mail", "E-mail", "Correo", "internet-mail"},
    {"org.sample.Files", "Files", "Arquivos", "Archivos", "system-file-manager"},
    {"org.sample.Terminal", "Terminal", "Terminal", "Terminal", "utilities-terminal"},
    {"org.sample.Photos", "Photo Studio", "Estúdio de fotos", "Estudio de fotos", "applications-graphics"},
    {"org.sample.Calendar", "Calendar", "Agenda", "Calendario", "office-calendar"},
    {"org.sample.Notes", "Notes", "Notas", "Notas", "accessories-notes"},
};
}

Sample::Sample()
    : Machine(QByteArray())
{
    root = m_dir.path().toLocal8Bit();
    for (const auto &app : kApps)
        put(QByteArray("/share/applications/") + app.id + ".desktop", QByteArray("[Desktop Entry]\nType=Application\nName=") + app.name + "\nName[pt]=" + app.pt + "\nName[es]=" + app.es + "\nIcon=" + app.icon + "\nExec=true\n");
    qputenv("XDG_DATA_DIRS", root + "/share:" + (qEnvironmentVariableIsEmpty("XDG_DATA_DIRS") ? QByteArray("/usr/local/share:/usr/share") : qgetenv("XDG_DATA_DIRS")));

    const auto app = [](const char *id) { return QByteArray("app.slice/app-org.sample.") + id + "@1f.service"; };
    const QByteArray session = "session.slice/plasma-", none;
    m_all = {
        {1, 0, "systemd", "/usr/lib/systemd/systemd --system", none, 0.02, 9, 1, 0, 0},
        {2, 0, "kthreadd", "", none, 0, 0, 1, 0, 0},
        {17, 2, "kworker/0:1", "", none, 0.05, 0, 1, 0, 0},
        {402, 1, "systemd-journald", "/usr/lib/systemd/systemd-journald", none, 0.03, 18, 1, 0.02, 0},
        {611, 1, "NetworkManager", "/usr/bin/NetworkManager --no-daemon", none, 0.04, 14, 4, 0, 0},
        {640, 1, "Xorg", "/usr/lib/Xorg :0", none, 0.9, 96, 9, 0, 0},
        {910, 1, "systemd", "/usr/lib/systemd/systemd --user", "init.scope", 0.01, 8, 1, 0},
        {951, 910, "kwin_x11", "/usr/bin/kwin_x11", session + "kwin_x11.service", 1.3, 142, 14, 0},
        {978, 910, "plasmashell", "/usr/bin/plasmashell --no-respawn", session + "plasmashell.service", 0.8, 318, 28, 0},
        {990, 910, "pipewire", "/usr/bin/pipewire", "session.slice/pipewire.service", 0.3, 12, 3, 0},
        {1204, 910, "browser", "/usr/bin/browser", app("Browser"), 2.6, 612, 74, 0.6},
        {1261, 1204, "Web Content", "/usr/lib/browser/content --tab 1", app("Browser"), 3.4, 488, 31, 0},
        {1274, 1204, "Web Content", "/usr/lib/browser/content --tab 2", app("Browser"), 1.1, 356, 29, 0},
        {1290, 1204, "Web Content", "/usr/lib/browser/content --tab 3", app("Browser"), 0.4, 274, 28, 0},
        {1311, 1204, "GPU Process", "/usr/lib/browser/gpu", app("Browser"), 1.2, 201, 17, 0},
        {1420, 910, "editor", "/usr/bin/editor /home/ana/projects/garden", app("Editor"), 1.9, 734, 42, 0.2},
        {1466, 1420, "language-server", "/usr/lib/editor/language-server --stdio", app("Editor"), 2.2, 911, 24, 0.1},
        {1502, 910, "music", "/usr/bin/music", app("Music"), 0.7, 164, 21, 0.1},
        {1533, 910, "mail", "/usr/bin/mail", app("Mail"), 0.2, 231, 19, 0},
        {1571, 910, "files", "/usr/bin/files /home/ana", app("Files"), 0.1, 88, 9, 0},
        {1610, 910, "terminal", "/usr/bin/terminal", app("Terminal"), 0.3, 71, 8, 0},
        {1622, 1610, "zsh", "/usr/bin/zsh", app("Terminal"), 0, 6, 1, 0},
        {1688, 1622, "ninja", "ninja -C build", app("Terminal"), 0.2, 12, 1, 0.4},
        {1701, 1688, "cc1plus", "/usr/lib/gcc/cc1plus -O2 src/garden.cpp", app("Terminal"), 6.2, 342, 1, 2.4, 1000, 'R'},
        {1740, 910, "photo-studio", "/usr/bin/photo-studio", app("Photos"), 0.6, 402, 26, 0.3},
        {1755, 1740, "filter-worker", "/usr/lib/photo-studio/filter-worker --effect bokeh", app("Photos"), 0.2, 158, 8, 0},
        {1790, 910, "calendar", "/usr/bin/calendar", app("Calendar"), 0.05, 94, 11, 0},
        {1812, 910, "notes", "/usr/bin/notes", app("Notes"), 0.05, 76, 9, 0},
    };
    put("/proc/cpuinfo", "processor\t: 0\nmodel name\t: Sample(R) Core(TM) S7-8 CPU @ 3.20GHz\n");
    put("/proc/self/mounts", "/dev/disk1p2 / ext4 rw 0 0\n/dev/disk1p2 /var/copy ext4 rw 0 0\n/dev/disk2p1 /run/media/ana/Photo\\040archive ext4 rw 0 0\n/dev/disk1p1 /boot vfat rw 0 0\ntmpfs /tmp tmpfs rw 0 0\nserver:/far /mnt/far nfs rw 0 0\n");
    for (const char *path : {"/sys/block/disk1/device/x", "/sys/block/disk2/device/x", "/sys/class/net/wlan0/device/x"})
        put(path, "");
    const struct {
        const char *dir, *name, *limit;
    } chips[] = {{"hwmon0", "acpitz", "0"}, {"hwmon1", "nvme", "84800"}, {"hwmon2", "coretemp", "100000"}, {"hwmon3", "iwlwifi_1", ""}};
    for (const auto &chip : chips) {
        const QByteArray at = QByteArray("/sys/class/hwmon/") + chip.dir;
        put(at + "/name", QByteArray(chip.name) + '\n');
        put(at + "/temp1_crit", chip.limit);
        put(at + "/temp1_input", "41000\n");
    }
    refresh();
    m_second = 0;
}

void Sample::put(const QByteArray &path, const QByteArray &text) const
{
    const QString file = QString::fromLocal8Bit(root + path);
    QFile out(file);
    if (!out.open(QIODevice::WriteOnly)) {
        QDir().mkpath(file.section(QLatin1Char('/'), 0, -2));
        if (!out.open(QIODevice::WriteOnly))
            qFatal("can't write the sample");
    }
    out.write(text);
}

double Sample::wave(double seed, double speed) const
{
    const double t = m_second * speed;
    return 0.5 + 0.22 * std::sin(t * 0.21 + seed * 7) + 0.17 * std::sin(t * 0.53 + seed * 3) + 0.11 * std::sin(t * 1.31 + seed);
}

void Sample::write(const Fake &p) const
{
    const QByteArray at = "/proc/" + QByteArray::number(p.pid);
    const bool kernel = p.pid == 2 || p.parent == 2;
    const double start = p.pid <= 2 ? p.pid : p.uid == 0 ? 300 + p.pid : p.pid < 1000 ? 9000 + p.pid : (Boot - 14400 + p.pid * 3 + p.born) * 100.0;
    put(at + "/stat", QByteArray::number(p.pid) + " (" + p.name.left(15) + ") " + p.state + ' ' + QByteArray::number(p.parent) + " 1 1 0 -1 " + (kernel ? "2097152" : "4194304") + " 0 0 0 0 " + n(p.ticks * 0.8) + ' ' + n(p.ticks - std::floor(p.ticks * 0.8)) + " 0 0 20 0 " + QByteArray::number(p.threads) + " 0 " + n(start) + " 0 0 0\n");
    const double pages = p.megabytes * 256.0 * (0.97 + 0.06 * wave(p.pid, 0.3));
    put(at + "/statm", n(pages * 4) + ' ' + n(pages * 1.3) + ' ' + n(pages * 0.3) + " 0 0 0 0\n");
    put(at + "/status", "Name:\tx\nUid:\t" + QByteArray::number(p.uid) + "\t0\t0\t0\n");
    put(at + "/cmdline", QByteArray(p.command).replace(' ', '\0'));
    put(at + "/io", "rchar: 0\nread_bytes: " + n(p.bytes * 0.6) + "\nwrite_bytes: " + n(p.bytes * 0.4) + "\ncancelled_write_bytes: 0\n");
    put(at + "/cgroup", p.uid == 0 ? "0::/system.slice/it.service\n" : "0::/user.slice/user-1000.slice/user@1000.service/" + p.group + '\n');
}

void Sample::refresh()
{
    if (frozen)
        return;
    ++m_second;
    double use = 1.2;
    for (Fake &p : m_all) {
        double cpu = p.cpu * (0.35 + 1.3 * wave(p.pid));
        if (p.name == "cc1plus")
            cpu *= 0.4 + 1.2 * wave(2, 0.7);
        if (p.name == "filter-worker" && m_second >= runaway) {
            cpu = 52 * qMin(1.0, (m_second - runaway + 1) / 4.0) + 5 * wave(3);
            p.megabytes = qMin(3400, 158 + (m_second - runaway) * 160);
            p.state = 'R';
        }
        use += cpu;
        p.ticks += cpu * 8;
        p.bytes += p.disk * 1048576 * 2 * wave(p.pid * 0.7);
        write(p);
    }
    QByteArray stat;
    double weights = 0, load[8];
    for (int i = 0; i < 8; ++i)
        weights += load[i] = 0.35 + wave(i * 1.7, 1.6);
    m_total += 100;
    double busy = 0;
    for (int i = 0; i < 8; ++i) {
        m_core[i] += qMin(99.0, use * 8 * load[i] / weights);
        busy += m_core[i];
        stat += "cpu" + QByteArray::number(i) + ' ' + n(m_core[i]) + " 0 0 " + n(m_total - m_core[i]) + " 0 0 0 0 0 0\n";
    }
    put("/proc/stat", "cpu  " + n(busy) + " 0 0 " + n(m_total * 8 - busy) + " 0 0 0 0 0 0\n" + stat + "ctxt 1\n");
    double memory = 1.9 * Gib;
    for (const Fake &p : std::as_const(m_all))
        memory += p.megabytes * 1048576.0;
    put("/proc/meminfo", "MemTotal:       16777216 kB\nMemFree:         3000000 kB\nMemAvailable:   " + n(16777216 - memory / 1024) + " kB\nBuffers:          212000 kB\nCached:          4300000 kB\nSwapCached:            0 kB\nSwapTotal:       4194304 kB\nSwapFree:        3827000 kB\nShmem:            310000 kB\nSReclaimable:     190000 kB\n");
    const double burst = std::pow(wave(5, 0.8), 3);
    m_down += 26e6 * burst + 3e5;
    m_up += 2.4e6 * wave(9) * wave(9);
    put("/proc/net/dev", "Inter-|   Receive                                                |  Transmit\n face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets\n    lo: 999999 1 0 0 0 0 0 0 999999 1 0 0 0 0 0 0\n wlan0: " + n(m_down) + " 1 0 0 0 0 0 0 " + n(m_up) + " 1 0 0 0 0 0 0\n  tun0: " + n(m_down) + " 1 0 0 0 0 0 0 " + n(m_up) + " 1 0 0 0 0 0 0\n");
    m_read += 88e6 * std::pow(wave(12, 1.3), 4);
    m_write += 54e6 * std::pow(wave(15, 1.1), 3);
    const QByteArray sums = " 1 0 " + n(m_read / 512) + " 0 1 0 " + n(m_write / 512) + " 0 0 0 0\n";
    put("/proc/diskstats", " 1 0 disk1" + sums + " 1 1 disk1p2" + sums + " 1 2 disk2 0 0 0 0 0 0 0 0 0 0 0\n 253 0 dm-0" + sums);
    put("/proc/uptime", n(Boot + m_second) + ".00 1.00\n");
    put("/proc/loadavg", QByteArray::number(use / 100 * 8 + 0.4, 'f', 2) + " 1.0 1.0 1/900 2000\n");
    for (int i = 0; i < 8; ++i)
        put("/sys/devices/system/cpu/cpu" + QByteArray::number(i) + "/cpufreq/scaling_cur_freq", n(1800000 + 2.6e6 * qMin(1.0, use / 60 + 0.2 * load[i])));
    put("/sys/class/hwmon/hwmon2/temp1_input", n(41000 + 420 * qMin(90.0, use) + 1500 * wave(1)));
    put("/sys/class/hwmon/hwmon1/temp1_input", n(43000 + 3000 * wave(4)));
    put("/sys/class/hwmon/hwmon3/temp1_input", n(46000 + 2000 * wave(6)));
}

bool Sample::space(const QString &path, qint64 *total, qint64 *available) const
{
    const bool first = path == QLatin1String("/");
    *total = (first ? 476 : 931) * Gib;
    *available = (first ? 171 : 118) * Gib;
    return true;
}

QVariantList Sample::nvidia()
{
    return {QVariantMap{{QStringLiteral("name"), QStringLiteral("Sample GX 60")}, {QStringLiteral("use"), 12 + 34 * wave(20, 0.9)}, {QStringLiteral("memoryUsed"), qint64((1.9 + 0.3 * wave(3)) * Gib)}, {QStringLiteral("memoryTotal"), qint64(8 * Gib)}, {QStringLiteral("heat"), 49 + 6 * wave(21, 0.3)}, {QStringLiteral("power"), 31 + 14 * wave(20, 0.9)}}};
}

int Sample::signal(int pid, quint64, int signal)
{
    for (qsizetype i = 0; i < m_all.size(); ++i) {
        if (m_all[i].pid != pid)
            continue;
        if (m_all[i].uid != 1000)
            return EPERM;
        if (signal != SIGKILL && m_all[i].name == "language-server") // one that doesn't listen
            return 0;
        QDir(QString::fromLocal8Bit(root + "/proc/" + QByteArray::number(pid))).removeRecursively();
        m_all.removeAt(i);
        return 0;
    }
    return ESRCH;
}
