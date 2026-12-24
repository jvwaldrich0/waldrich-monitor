// SPDX-License-Identifier: GPL-3.0-or-later
#include "rows.h"
#include "apps.h"

#include <algorithm>
#include <functional>

using namespace Qt::StringLiterals;

Rows::Rows(QObject *parent)
    : QAbstractListModel(parent)
{
    connect(this, &Rows::changed, this, &Rows::build);
}

void Rows::setMonitor(Monitor *monitor)
{
    if (monitor == m_monitor)
        return;
    if (m_monitor)
        m_monitor->disconnect(this);
    m_monitor = monitor;
    if (monitor)
        connect(monitor, &Monitor::processed, this, &Rows::build);
    Q_EMIT changed();
}

bool Rows::inScope(const Proc &p) const
{
    return m_scope == u"all" || (m_scope == u"mine" ? p.mine : !p.mine && !p.kernel);
}

bool Rows::matches(const Proc &p) const
{
    const QString words = m_words.trimmed();
    if (words.isEmpty())
        return true;
    if (QString::number(p.pid) == words)
        return true;
    return p.name.contains(words, Qt::CaseInsensitive) || p.command.contains(words, Qt::CaseInsensitive) || p.user.compare(words, Qt::CaseInsensitive) == 0 || Apps::face(p.app).name.contains(words, Qt::CaseInsensitive);
}

void Rows::order(QList<int> &list) const
{
    const QList<Proc> &procs = m_monitor->procs();
    const auto less = [&](const Proc &a, const Proc &b) -> int { // below zero when a is smaller
        const auto sign = [](auto x, auto y) { return x < y ? -1 : x > y ? 1 : 0; };
        if (m_sort == u"name")
            return a.name.localeAwareCompare(b.name);
        if (m_sort == u"user")
            return a.user.compare(b.user);
        if (m_sort == u"memory")
            return sign(a.memory, b.memory);
        if (m_sort == u"disk")
            return sign(a.reading + a.writing, b.reading + b.writing);
        if (m_sort == u"pid")
            return sign(a.pid, b.pid);
        return sign(a.cpu, b.cpu);
    };
    std::ranges::sort(list, [&](int x, int y) {
        const Proc &a = procs[x], &b = procs[y];
        const int d = less(a, b);
        if (d)
            return m_down ? d > 0 : d < 0;
        return a.memory != b.memory ? a.memory > b.memory : a.pid < b.pid; // else those at 0 would dance
    });
}

QList<Rows::Row> Rows::appRows() const
{
    const QList<Proc> &procs = m_monitor->procs();
    const QList<App> &apps = m_monitor->apps();
    QList<std::pair<QString, int>> all;
    const QString words = m_words.trimmed();
    for (int i = 0; i < apps.size(); ++i)
        if (words.isEmpty() || std::ranges::any_of(apps[i].members, [&](int p) { return matches(procs[p]); }))
            all.append({Apps::face(apps[i].id).name, i});
    std::ranges::sort(all, [&](const auto &x, const auto &y) {
        const App &a = apps[x.second], &b = apps[y.second];
        if (a.closed() != b.closed()) // what isn't an app goes last
            return b.closed();
        const double p = m_sort == u"memory" ? double(a.memory - b.memory) : m_sort == u"disk" ? a.reading + a.writing - b.reading - b.writing : m_sort == u"cpu" ? a.cpu - b.cpu : 0;
        if (p != 0)
            return m_down ? p > 0 : p < 0;
        const int n = x.first.localeAwareCompare(y.first);
        if (n)
            return m_sort == u"name" && m_down ? n > 0 : n < 0;
        return a.id < b.id;
    });
    QList<Row> out;
    for (const auto &[name, i] : std::as_const(all)) {
        const App &app = apps[i];
        const bool open = m_open.contains(app.id);
        out.append({.app = i, .folds = app.members.size() > 1, .open = open, .key = app.id, .cpu = app.cpu, .disk = app.reading + app.writing, .memory = app.memory});
        if (!open || app.members.size() < 2)
            continue;
        QList<int> inside = app.members;
        order(inside);
        for (int p : std::as_const(inside))
            out.append({.proc = p, .depth = 1, .key = procs[p].key(), .cpu = procs[p].cpu, .disk = procs[p].reading + procs[p].writing, .memory = procs[p].memory});
    }
    return out;
}

QList<Rows::Row> Rows::flatRows() const
{
    const QList<Proc> &procs = m_monitor->procs();
    QList<int> list;
    for (int i = 0; i < procs.size(); ++i)
        if (inScope(procs[i]) && matches(procs[i]))
            list.append(i);
    order(list);
    if (const QString words = m_words.trimmed(); !words.isEmpty()) // its name says more than its command
        std::ranges::stable_partition(list, [&](int i) { return procs[i].name.contains(words, Qt::CaseInsensitive); });
    QList<Row> out;
    for (int p : std::as_const(list))
        out.append({.proc = p, .key = procs[p].key(), .cpu = procs[p].cpu, .disk = procs[p].reading + procs[p].writing, .memory = procs[p].memory});
    return out;
}

QList<Rows::Row> Rows::treeRows() const
{
    const QList<Proc> &procs = m_monitor->procs();
    QHash<int, int> places; // pid to place
    for (int i = 0; i < procs.size(); ++i)
        places.insert(procs[i].pid, i);
    // With words, what is above of a match stays, to tell where it is.
    QSet<int> kept;
    for (int i = 0; i < procs.size(); ++i) {
        if (!inScope(procs[i]) || !matches(procs[i]))
            continue;
        for (int k = i; k >= 0 && !kept.contains(k) && (k == i || inScope(procs[k])); k = places.value(procs[k].parent, -1))
            kept.insert(k);
    }
    QHash<int, QList<int>> inside;
    for (int i : std::as_const(kept)) {
        const int above = places.value(procs[i].parent, -1);
        inside[kept.contains(above) && above != i ? above : -1].append(i);
    }
    QList<Row> out;
    const bool all = !m_words.trimmed().isEmpty();
    const std::function<void(int, int)> add = [&](int above, int depth) {
        QList<int> list = inside.value(above);
        order(list);
        for (int i : std::as_const(list)) {
            Row row{.proc = i, .depth = depth, .folds = inside.contains(i), .key = procs[i].key()};
            row.open = row.folds && (all || !m_closed.contains(row.key));
            const std::function<void(int)> sum = [&](int k) {
                row.cpu += procs[k].cpu;
                row.disk += procs[k].reading + procs[k].writing;
                row.memory += procs[k].memory;
                if (!row.open)
                    for (int child : inside.value(k))
                        sum(child);
            };
            sum(i);
            out.append(row);
            if (row.open && depth < 60)
                add(i, depth + 1);
        }
    };
    add(-1, 0);
    return out;
}

void Rows::build()
{
    const int before = m_rows.size();
    const QList<Row> next = !m_monitor ? QList<Row>() : m_apps ? appRows() : m_tree ? treeRows() : flatRows();
    // The lines stay where they are and change what they say, as in htop: only the visible ones cost.
    const int after = next.size(), common = qMin(before, after);
    if (after < before) {
        beginRemoveRows({}, after, before - 1);
        m_rows = next;
        endRemoveRows();
    } else if (after > before) {
        beginInsertRows({}, before, after - 1);
        m_rows = next;
        endInsertRows();
    } else {
        m_rows = next;
    }
    if (common)
        Q_EMIT dataChanged(index(0), index(common - 1));
    Q_EMIT counted();
}

QVariantMap Rows::at(int row) const
{
    if (row < 0 || row >= m_rows.size() || !m_monitor)
        return {};
    const Row &r = m_rows[row];
    QVariantMap out{{u"key"_s, r.key}, {u"depth"_s, r.depth}, {u"folds"_s, r.folds}, {u"open"_s, r.open}, {u"cpu"_s, r.cpu}, {u"memory"_s, r.memory}, {u"disk"_s, r.disk}, {u"app"_s, r.app >= 0}};
    if (r.app >= 0) {
        const App &app = m_monitor->apps()[r.app];
        const Apps::Face face = Apps::face(app.id);
        out.insert({{u"name"_s, face.name}, {u"icon"_s, face.icon}, {u"count"_s, app.members.size()}, {u"mine"_s, !app.closed()}, {u"user"_s, QString()}, {u"pid"_s, 0}, {u"state"_s, QString()}});
    } else {
        const Proc &p = m_monitor->procs()[r.proc];
        out.insert({{u"name"_s, p.name}, {u"icon"_s, m_apps ? QString() : Apps::face(p.app).icon}, {u"count"_s, 1}, {u"mine"_s, p.mine}, {u"user"_s, p.user}, {u"pid"_s, p.pid}, {u"state"_s, QString(QChar::fromLatin1(p.state))}});
    }
    return out;
}

QVariant Rows::data(const QModelIndex &index, int role) const
{
    return role == Qt::UserRole && index.isValid() ? at(index.row()) : QVariant();
}

int Rows::find(const QString &key) const
{
    for (int i = 0; i < m_rows.size(); ++i)
        if (m_rows[i].key == key)
            return i;
    return -1;
}

void Rows::fold(const QString &key, bool open)
{
    if (m_apps)
        open ? (void)m_open.insert(key) : (void)m_open.remove(key);
    else
        open ? (void)m_closed.remove(key) : (void)m_closed.insert(key);
    build();
}

void Rows::reveal(const QString &key)
{
    if (!m_monitor)
        return;
    const QList<Proc> &procs = m_monitor->procs();
    const auto it = std::ranges::find_if(procs, [&](const Proc &p) { return p.key() == key; });
    if (it == procs.end())
        return;
    if (m_apps) {
        m_open.insert(it->app);
    } else {
        for (int pid = it->parent, i = 0; pid > 0 && i < 60; ++i) {
            const auto above = std::ranges::find_if(procs, [&](const Proc &p) { return p.pid == pid; });
            if (above == procs.end())
                break;
            m_closed.remove(above->key());
            pid = above->parent;
        }
    }
    build();
}
