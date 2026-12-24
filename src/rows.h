// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "monitor.h"

#include <QAbstractListModel>
#include <QPointer>

// What the list shows: apps with their processes inside, or processes in one level or as a tree.
class Rows : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Monitor *monitor READ monitor WRITE setMonitor NOTIFY changed)
    Q_PROPERTY(bool apps MEMBER m_apps NOTIFY changed)
    Q_PROPERTY(bool tree MEMBER m_tree NOTIFY changed)
    Q_PROPERTY(QString scope MEMBER m_scope NOTIFY changed) // mine, system or all
    Q_PROPERTY(QString words MEMBER m_words NOTIFY changed)
    Q_PROPERTY(QString sort MEMBER m_sort NOTIFY changed) // name, cpu, memory, disk, user or pid
    Q_PROPERTY(bool down MEMBER m_down NOTIFY changed) // the biggest first
    Q_PROPERTY(int count READ count NOTIFY counted)

public:
    explicit Rows(QObject *parent = nullptr);
    Monitor *monitor() const { return m_monitor; }
    void setMonitor(Monitor *monitor);
    int count() const { return m_rows.size(); }
    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : m_rows.size(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override { return {{Qt::UserRole, "item"}}; }

    Q_INVOKABLE QVariantMap at(int row) const;
    Q_INVOKABLE int find(const QString &key) const;
    Q_INVOKABLE void fold(const QString &key, bool open);
    Q_INVOKABLE void reveal(const QString &key); // opens what is above it

Q_SIGNALS:
    void changed();
    void counted();

private:
    struct Row {
        int app = -1, proc = -1; // place in the lists of the monitor
        int depth = 0;
        bool folds = false, open = false;
        QString key;
        double cpu = 0, disk = 0; // with what is inside of it when it is closed
        qint64 memory = 0;
    };
    void build();
    QList<Row> appRows() const;
    QList<Row> flatRows() const;
    QList<Row> treeRows() const;
    bool matches(const Proc &p) const;
    bool inScope(const Proc &p) const;
    void order(QList<int> &procs) const;

    QPointer<Monitor> m_monitor;
    QList<Row> m_rows;
    QSet<QString> m_open, m_closed; // apps begin closed, branches begin open
    QString m_scope = QStringLiteral("mine"), m_words, m_sort = QStringLiteral("cpu");
    bool m_apps = true, m_tree = false, m_down = true;
};
