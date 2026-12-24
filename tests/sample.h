// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "machine.h"

#include <QTemporaryDir>

// A made-up computer: it writes a small /proc and /sys, a second further each time, that the real reader
// reads. No signal leaves it.
class Sample : public Machine
{
public:
    Sample();
    void refresh() override;
    qint64 now() const override { return m_second * 1000LL; }
    uint me() const override { return 1000; }
    int cores() const override { return 8; }
    QString user(uint uid) const override { return uid == 1000 ? QStringLiteral("ana") : QStringLiteral("root"); }
    bool space(const QString &path, qint64 *total, qint64 *available) const override;
    QVariantList nvidia() override;
    void rest() override { ++rests; }
    int signal(int pid, quint64 start, int signal) override;

    int rests = 0;
    bool frozen = false; // the clock doesn't move by itself
    int second() const { return m_second; }
    int runaway = 34; // when a program goes wild

private:
    struct Fake {
        int pid, parent;
        QByteArray name, command, group; // group is the unit of systemd
        double cpu; // of the whole computer
        int megabytes, threads;
        double disk; // MB/s
        uint uid = 1000;
        char state = 'S';
        double ticks = 0, bytes = 0;
        int born = 0;
    };
    void put(const QByteArray &path, const QByteArray &text) const;
    void write(const Fake &p) const;
    double wave(double seed, double speed = 1) const; // 0 to 1, without jumps

    QTemporaryDir m_dir;
    QList<Fake> m_all;
    int m_second = 0;
    double m_core[8] = {}, m_total = 0, m_down = 8.1e9, m_up = 1.2e9, m_read = 4e10, m_write = 3e10, m_card = 0;
};
