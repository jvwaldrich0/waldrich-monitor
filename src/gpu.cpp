// SPDX-License-Identifier: GPL-3.0-or-later
// NVIDIA cards, through the library of their driver when it is installed.
#include "machine.h"

#include <QDir>
#include <dlfcn.h>

using namespace Qt::StringLiterals;

namespace
{
// The part of NVML that is used here. Its functions and structures don't change between versions.
struct Nvml {
    using Device = void *;
    struct Use {
        unsigned gpu, memory;
    };
    struct Memory {
        unsigned long long total, free, used;
    };
    int (*init)() = nullptr;
    int (*shutdown)() = nullptr;
    int (*count)(unsigned *) = nullptr;
    int (*device)(unsigned, Device *) = nullptr;
    int (*name)(Device, char *, unsigned) = nullptr;
    int (*use)(Device, Use *) = nullptr;
    int (*memory)(Device, Memory *) = nullptr;
    int (*heat)(Device, int, unsigned *) = nullptr;
    int (*power)(Device, unsigned *) = nullptr;
    bool there = false, open = false;

    Nvml()
    {
        void *library = dlopen("libnvidia-ml.so.1", RTLD_LAZY | RTLD_LOCAL);
        if (!library)
            return;
        there = true;
        const auto find = [&](auto &function, const char *symbol) {
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(dlsym(library, symbol));
            there = there && function;
        };
        find(init, "nvmlInit_v2");
        find(shutdown, "nvmlShutdown");
        find(count, "nvmlDeviceGetCount_v2");
        find(device, "nvmlDeviceGetHandleByIndex_v2");
        find(name, "nvmlDeviceGetName");
        find(use, "nvmlDeviceGetUtilizationRates");
        find(memory, "nvmlDeviceGetMemoryInfo");
        find(heat, "nvmlDeviceGetTemperature");
        find(power, "nvmlDeviceGetPowerUsage");
    }
};

Nvml &nvml()
{
    static Nvml it;
    return it;
}

enum class Card { None, Asleep, Awake };

Card state(const QByteArray &root, bool *saves)
{
    const QByteArray base = root + "/sys/bus/pci/drivers/nvidia/";
    Card found = Card::None;
    for (const QString &name : QDir(QString::fromLocal8Bit(base)).entryList({u"*:*"_s}, QDir::Dirs)) {
        const QByteArray power = base + name.toLocal8Bit() + "/power/";
        *saves = Reader::file(power + "control").trimmed() == "auto";
        if (Reader::file(power + "runtime_status").trimmed() != "suspended")
            return Card::Awake;
        found = Card::Asleep;
    }
    return found;
}
}

void Machine::rest()
{
    if (!nvml().open)
        return;
    nvml().shutdown();
    nvml().open = false;
}

QVariantList Machine::nvidia()
{
    bool saves = false;
    const Card card = state(root, &saves);
    if (card == Card::None || !nvml().there)
        return {};
    // Asking wakes the card, and keeps a laptop's one from sleeping: let it be when it has nothing to do.
    if (card == Card::Asleep || now() < m_quietUntil) {
        rest();
        if (m_cards.isEmpty())
            m_cards = {QVariantMap{{u"name"_s, u"NVIDIA"_s}}};
        for (QVariant &it : m_cards) {
            QVariantMap last = it.toMap();
            last[u"use"_s] = 0.0;
            last[u"asleep"_s] = card == Card::Asleep;
            it = last;
        }
        return m_cards;
    }
    Nvml &n = nvml();
    if (!n.open && n.init() != 0)
        return {};
    n.open = true;
    unsigned count = 0;
    n.count(&count);
    QVariantList out;
    bool busy = false;
    for (unsigned i = 0; i < count; ++i) {
        Nvml::Device device;
        if (n.device(i, &device) != 0)
            continue;
        char name[96] = "";
        Nvml::Use use{};
        Nvml::Memory memory{};
        unsigned heat = 0, power = 0;
        n.name(device, name, sizeof name);
        n.use(device, &use);
        n.memory(device, &memory);
        n.heat(device, 0, &heat);
        QVariantMap card{{u"name"_s, QString::fromUtf8(name).remove(u"NVIDIA "_s).remove(u" Laptop GPU"_s)}, {u"use"_s, double(use.gpu)}, {u"memoryUsed"_s, qint64(memory.used)}, {u"memoryTotal"_s, qint64(memory.total)}, {u"heat"_s, double(heat)}};
        if (n.power(device, &power) == 0)
            card[u"power"_s] = power / 1000.0;
        busy |= use.gpu > 0;
        out.append(card);
    }
    m_idle = busy ? 0 : m_idle + 1;
    if (saves && m_idle >= 20) {
        m_idle = 0;
        m_quietUntil = now() + 30000;
    }
    m_cards = out;
    return out;
}
