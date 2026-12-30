// SPDX-License-Identifier: GPL-3.0-or-later
// The reader and the list against a made-up computer, and signals against programs started here.
#include "apps.h"
#include "monitor.h"
#include "rows.h"
#include "sample.h"

#include <QElapsedTimer>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <csignal>

using namespace Qt::StringLiterals;

class TestMonitor : public QObject
{
    Q_OBJECT
    // a monitor of a made-up computer, after some seconds
    static std::pair<std::unique_ptr<Monitor>, Sample *> made(int seconds = 6)
    {
        auto sample = std::make_unique<Sample>();
        Sample *it = sample.get();
        auto monitor = std::make_unique<Monitor>(std::move(sample), false);
        for (int i = 0; i < seconds; ++i)
            monitor->step();
        return {std::move(monitor), it};
    }
    static QString key(const Monitor &monitor, const QString &name)
    {
        for (const Proc &p : monitor.procs())
            if (p.name == name)
                return p.key();
        return {};
    }
    static QStringList names(const Rows &rows)
    {
        QStringList out;
        for (int i = 0; i < rows.count(); ++i)
            out.append(QString(rows.at(i)[u"depth"_s].toInt(), u'>') + rows.at(i)[u"name"_s].toString());
        return out;
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName(u"waldrich-monitor-test"_s);
        QCoreApplication::setApplicationName(u"waldrich-monitor-test"_s);
        QLocale::setDefault(QLocale::c());
    }

    void computer()
    {
        const auto [monitor, sample] = made(8);
        const QVariantMap now = monitor->now();
        QCOMPARE(now[u"cpuName"_s].toString(), u"Sample Core S7-8"_s);
        QCOMPARE(now[u"cores"_s].toList().size(), 8);
        QVERIFY(now[u"cpu"_s].toDouble() > 5 && now[u"cpu"_s].toDouble() < 60);
        QCOMPARE(now[u"memoryTotal"_s].toLongLong(), 16LL << 30);
        QVERIFY(now[u"memoryUsed"_s].toLongLong() > 1LL << 30);
        QCOMPARE(now[u"swapUsed"_s].toLongLong(), (4194304LL - 3827000) * 1024);
        QVERIFY(now[u"clock"_s].toDouble() > 1.5);
        QCOMPARE(now[u"uptime"_s].toLongLong(), 273600 + sample->second());
    }

    void once() // what goes through two devices counts one time
    {
        const auto [monitor, sample] = made(8);
        const QVariantMap now = monitor->now();
        QVERIFY(now[u"received"_s].toLongLong() < 9000000000LL); // tun0 has the same again
        QVERIFY(now[u"down"_s].toDouble() > 0);
        const QVariantList disks = now[u"disks"_s].toList();
        QCOMPARE(disks.size(), 2); // not the boot one, nor the copy, nor the one of a server
        QCOMPARE(disks[1].toMap()[u"path"_s].toString(), u"/run/media/ana/Photo archive"_s);
        QVERIFY(now[u"reading"_s].toDouble() < 100e6); // the partition and dm-0 repeat the disk
    }

    void heat()
    {
        const auto [monitor, sample] = made(4);
        const QVariantList heat = monitor->now()[u"heat"_s].toList();
        QCOMPARE(heat.size(), 3); // without the one of the board
        QCOMPARE(heat[0].toMap()[u"kind"_s].toString(), u"cpu"_s);
        QCOMPARE(heat[0].toMap()[u"limit"_s].toDouble(), 100.0);
        QVERIFY(heat[0].toMap()[u"value"_s].toDouble() > 40);
        QCOMPARE(heat[2].toMap()[u"limit"_s].toDouble(), 85.0); // it doesn't say one
    }

    void appIds_data()
    {
        QTest::addColumn<QByteArray>("cgroup");
        QTest::addColumn<QString>("id");
        QTest::newRow("service") << QByteArray("0::/user.slice/user@1000.service/app.slice/app-org.sample.Music@af09.service\n") << u"org.sample.Music"_s;
        QTest::newRow("scope") << QByteArray("0::/user.slice/user@1000.service/app.slice/app-org.sample.Music-4312.scope\n") << u"org.sample.Music"_s;
        QTest::newRow("scope inside") << QByteArray("0::/user.slice/user@1000.service/app.slice/app-org.sample.Music-4312.scope/tab(9).scope\n") << u"org.sample.Music"_s;
        QTest::newRow("launcher") << QByteArray("0::/user.slice/user@1000.service/app.slice/app-flatpak-org.sample.Music-4312.scope\n") << u"org.sample.Music"_s;
        QTest::newRow("escaped") << QByteArray("0::/app.slice/app-some\\x2dthing@af09.service\n") << u"some-thing"_s;
        QTest::newRow("autostart") << QByteArray("0::/app.slice/app-org.sample.Music@autostart.service\n") << u"org.sample.Music"_s;
        QTest::newRow("session") << QByteArray("0::/user.slice/user@1000.service/session.slice/plasma-kwin_x11.service\n") << u"session"_s;
        QTest::newRow("nothing") << QByteArray() << u"session"_s;
    }
    void appIds()
    {
        const Sample sample; // it has the .desktop files
        QFETCH(QByteArray, cgroup);
        QFETCH(QString, id);
        QCOMPARE(Apps::idOf(cgroup, true), id);
        QCOMPARE(Apps::idOf(cgroup, false), u"system"_s);
        QCOMPARE(Apps::face(u"org.sample.Music"_s).name, u"Music"_s);
    }

    void processes()
    {
        const auto [monitor, sample] = made(8);
        const QVariantMap it = monitor->info(key(*monitor, u"language-server"_s));
        QCOMPARE(it[u"of"_s].toString(), u"Code Editor"_s);
        QCOMPARE(it[u"parent"_s].toString(), u"editor"_s);
        QCOMPARE(it[u"user"_s].toString(), u"ana"_s);
        QCOMPARE(it[u"command"_s].toString(), u"/usr/lib/editor/language-server --stdio"_s);
        QVERIFY(it[u"cpu"_s].toDouble() > 0.2 && it[u"cpu"_s].toDouble() < 6);
        QVERIFY(qAbs(it[u"memory"_s].toLongLong() / 1048576 - 911) < 60);
        QVERIFY(it[u"mine"_s].toBool() && !it[u"vital"_s].toBool());
        // a name with a space, one that the kernel cuts, and one of the kernel
        QVERIFY(!key(*monitor, u"Web Content"_s).isEmpty());
        QVERIFY(!key(*monitor, u"systemd-journald"_s).isEmpty());
        QVERIFY(monitor->info(key(*monitor, u"kthreadd"_s))[u"kernel"_s].toBool());
        const QVariantList parts = monitor->info(u"org.sample.Browser"_s)[u"busiest"_s].toList();
        QCOMPARE(parts.size(), 5);
        QVERIFY(parts.first().toMap()[u"cpu"_s].toDouble() >= parts.last().toMap()[u"cpu"_s].toDouble());
        QVERIFY(monitor->info(key(*monitor, u"kwin_x11"_s))[u"vital"_s].toBool());
        QVERIFY(monitor->info(u"1:999"_s).isEmpty()); // that number, but another process
        // the list agrees with the total
        double sum = 0;
        for (const Proc &p : monitor->procs())
            sum += p.cpu;
        QVERIFY2(qAbs(sum - monitor->now()[u"cpu"_s].toDouble()) < 8, qPrintable(QString::number(sum)));
    }

    void byApp()
    {
        const auto [monitor, sample] = made(50); // the photo studio went wild
        Rows rows;
        rows.setMonitor(monitor.get());
        QCOMPARE(names(rows).first(), u"Photo Studio"_s);
        QCOMPARE(names(rows).mid(9), (QStringList{u""_s, u""_s})); // what isn't an app goes last
        QCOMPARE(monitor->top().first().toMap()[u"name"_s].toString(), u"Photo Studio"_s);
        QCOMPARE(monitor->top().size(), 5);
        rows.fold(u"org.sample.Photos"_s, true);
        QCOMPARE(names(rows).mid(0, 3), (QStringList{u"Photo Studio"_s, u">filter-worker"_s, u">photo-studio"_s}));
        rows.setProperty("sort", u"name"_s);
        rows.setProperty("down", false);
        QCOMPARE(names(rows).first(), u"Calendar"_s);
        rows.setProperty("words", u"language"_s);
        QCOMPARE(names(rows), QStringList{u"Code Editor"_s});
    }

    void byProcess()
    {
        const auto [monitor, sample] = made(8);
        Rows rows;
        rows.setMonitor(monitor.get());
        rows.setProperty("apps", false);
        rows.setProperty("sort", u"memory"_s);
        QCOMPARE(names(rows).mid(0, 2), (QStringList{u"language-server"_s, u"editor"_s}));
        QVERIFY(!names(rows).contains(u"Xorg"_s));
        rows.setProperty("scope", u"system"_s);
        QVERIFY(names(rows).contains(u"Xorg"_s) && !names(rows).contains(u"kthreadd"_s) && !names(rows).contains(u"zsh"_s));
        rows.setProperty("scope", u"all"_s);
        QCOMPARE(rows.count(), monitor->procs().size());
        rows.setProperty("words", u"1622"_s);
        QCOMPARE(names(rows), QStringList{u"zsh"_s});
        rows.setProperty("words", u"garden.cpp"_s); // in the command
        QCOMPARE(names(rows), QStringList{u"cc1plus"_s});
        rows.setProperty("words", u"root"_s);
        QCOMPARE(rows.count(), 6);
        rows.setProperty("words", u"editor"_s); // the name goes before the command and the app
        QCOMPARE(names(rows), (QStringList{u"editor"_s, u"language-server"_s}));
    }

    void tree()
    {
        const auto [monitor, sample] = made(8);
        Rows rows;
        rows.setMonitor(monitor.get());
        rows.setProperty("apps", false);
        rows.setProperty("tree", true);
        rows.setProperty("words", u"cc1plus"_s);
        QCOMPARE(names(rows), (QStringList{u"systemd"_s, u">terminal"_s, u">>zsh"_s, u">>>ninja"_s, u">>>>cc1plus"_s}));
        rows.setProperty("words", QString());
        const QString terminal = key(*monitor, u"terminal"_s);
        QVERIFY(names(rows).contains(u">>zsh"_s));
        const double alone = rows.at(rows.find(terminal))[u"cpu"_s].toDouble();
        rows.fold(terminal, false);
        QVERIFY(!names(rows).contains(u">>zsh"_s));
        QVERIFY(rows.at(rows.find(terminal))[u"cpu"_s].toDouble() > alone); // closed, it counts what is inside
        rows.reveal(key(*monitor, u"cc1plus"_s));
        QVERIFY(rows.find(key(*monitor, u"cc1plus"_s)) > 0);
        // in every order it has each one a single time
        for (const char *sort : {"name", "cpu", "memory", "disk", "user", "pid"}) {
            rows.setProperty("sort", QString::fromLatin1(sort));
            rows.setProperty("scope", u"all"_s);
            QCOMPARE(rows.count(), monitor->procs().size());
        }
    }

    void end()
    {
        auto [monitor, sample] = made(8);
        QSignalSpy ended(monitor.get(), &Monitor::ended), stubborn(monitor.get(), &Monitor::stubborn);
        QVERIFY(!monitor->end(key(*monitor, u"Xorg"_s), true).isEmpty()); // of root
        QVERIFY(!monitor->end(u"session"_s, false).isEmpty()); // not an app
        QVERIFY(!monitor->end(u"77:1"_s, false).isEmpty());
        QCOMPARE(monitor->end(u"org.sample.Browser"_s, false), QString());
        for (int i = 0; i < 2; ++i)
            monitor->step();
        QCOMPARE(ended.size(), 1);
        QCOMPARE(ended[0][0].toString(), u"Web Browser"_s);
        QVERIFY(key(*monitor, u"Web Content"_s).isEmpty());
        // one that doesn't listen
        const QString deaf = key(*monitor, u"language-server"_s);
        QCOMPARE(monitor->end(deaf, false), QString());
        for (int i = 0; i < 8; ++i)
            monitor->step();
        QCOMPARE(stubborn.size(), 1);
        QCOMPARE(stubborn[0][0].toString(), deaf);
        QCOMPARE(monitor->end(deaf, true), QString());
        for (int i = 0; i < 2; ++i)
            monitor->step();
        QCOMPARE(ended.size(), 2);
    }

    void rest() // it stops when nobody looks, and leaves a hole
    {
        auto [monitor, sample] = made(8);
        monitor->setWatched(true);
        QTest::qWait(400);
        monitor->setWatched(false);
        QCOMPARE(sample->rests, 1);
        const int second = sample->second();
        QTest::qWait(1500);
        QCOMPARE(sample->second(), second);
        for (int i = 0; i < 5; ++i)
            sample->refresh(); // time goes by
        monitor->setWatched(true);
        const auto cpu = monitor->past()[u"cpu"_s].value<QList<qreal>>();
        QVERIFY(std::isnan(cpu.last()) && std::isnan(cpu[cpu.size() - 5]) && !std::isnan(cpu[cpu.size() - 6]));
        monitor->setWatched(false);
    }

    void signals_()
    {
        Machine machine;
        const auto start = [](int pid) { return Reader::file("/proc/" + QByteArray::number(pid) + "/stat").split(' ').value(21).toULongLong(); };
        QProcess dummy;
        dummy.start(u"sleep"_s, {u"60"_s});
        QVERIFY(dummy.waitForStarted());
        const int pid = dummy.processId();
        QTest::qWait(100);
        QCOMPARE(machine.signal(pid, start(pid) + 1, SIGKILL), ESRCH); // another one with its number
        QCOMPARE(dummy.state(), QProcess::Running);
        QCOMPARE(machine.signal(1, start(1), SIGTERM), EPERM);
        QCOMPARE(machine.signal(0, 0, SIGTERM), EPERM);
        QCOMPARE(machine.signal(-1, 0, SIGTERM), EPERM);
        QCOMPARE(machine.signal(pid, start(pid), SIGTERM), 0);
        QVERIFY(dummy.waitForFinished(3000));
        QCOMPARE(machine.signal(pid, 1, SIGTERM), ESRCH);
    }

    void thisComputer() // only reads
    {
        Monitor monitor(std::make_unique<Machine>());
        QSignalSpy read(&monitor, &Monitor::processed);
        monitor.setWatched(true);
        QVERIFY(read.wait(5000));
        QVERIFY(monitor.now()[u"memoryTotal"_s].toLongLong() > 0);
        const auto me = std::ranges::find_if(monitor.procs(), [](const Proc &p) { return p.pid == getpid(); });
        QVERIFY(me != monitor.procs().end());
        QVERIFY(me->mine && me->memory > 0);
        QCOMPARE(me->name, u"tst_monitor"_s);
    }

    void fast()
    {
        Machine machine;
        Reader reader(&machine);
        reader.read(true, true);
        QElapsedTimer clock;
        clock.start();
        for (int i = 0; i < 10; ++i)
            reader.read(true, true);
        qInfo("one reading with all processes: %.1f ms", clock.nsecsElapsed() / 1e7);
        clock.restart();
        for (int i = 0; i < 10; ++i)
            reader.read(false, true);
        qInfo("one without them: %.1f ms", clock.nsecsElapsed() / 1e7);
    }
};

QTEST_GUILESS_MAIN(TestMonitor)
#include "tst_monitor.moc"
