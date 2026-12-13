// thread.cpp —— 评测线程实现（调用 core 层原语，保留原版命令拼接方式）
#include "thread.h"
#include "core.h"
#include "setupinfo.h"
#include "stat.h"

#include <QDir>
#include <QFile>
#include <cstdio>
#include <cstring>
#include <unistd.h>

MyThread::MyThread(CSetupInfo* setup, MyStat* stat, QObject* parent)
    : QThread(parent), m_setup(setup), m_stat(stat) {}

void MyThread::run()
{
    bool allOk = true;
    for (int i = 0; i < m_players.size() && !m_stop; ++i) {
        emit startEvalPlayer(i);
        bool ok = false;
        evalPlayer(m_players[i], 0, &ok);
        emit endEvalPlayer(i, ok);
        if (!ok) allOk = false;
    }
    emit evalComplete(allOk);
}

// 0x66440 —— 原版：chdir + system("find -name \"*\"|xargs -l1 unlink;")
bool MyThread::gotoDir(const QString& dir)
{
    if (::chdir(dir.toLatin1().constData()) != 0)
        return false;
    // 原版行为：清理工作目录（无引号，文件名含特殊字符时 xargs 会报错）
    ::system("find -name \"*\"|xargs -l1 unlink;");
    return true;
}

// 0x64520 —— 逐题评测
bool MyThread::evalPlayer(const QString& player, int day, bool* ok)
{
    if (ok) *ok = false;
    if (!m_setup || !m_day) return false;

    const QString home = m_day->getHome();
    const QString work = QString("%1/%2").arg(home, player);

    // 原版：%s/%s/day%d/%s 拼接后 chdir
    QDir().mkpath(work);
    if (!gotoDir(work))
        return false;

    bool allOk = true;
    for (int i = 0; i < m_day->getTaskNum(); ++i) {
        CTaskInfo* t = m_day->getTaskInfo(i);
        if (!t) continue;

        CTaskInfoC c;
        c.home = t->getHome().toStdString();
        c.taskname = t->getTaskname().toStdString();
        c.plugname = t->getPlugname().toStdString();
        c.timelimit = (float)t->getTimelimit();
        c.memlimit = t->getMemlimit();
        c.samplenum = t->getSamplenum();

        int total = 0;
        FILE* log = nullptr;
        int rc = TaskTest(&c, log, &total);
        const bool okTask = (rc >= 0);

        if (m_stat) {
            auto ps = m_stat->getPlayerStat(player);
            TaskResult r;
            r.taskname = t->getTaskname();
            r.score = total;
            r.solved = okTask;
            ps.setTask(t->getTaskname(), r);
            m_stat->players()[player] = ps;
        }

        emit evalOneTaskComplete(player, i, total, okTask);
        if (!okTask) allOk = false;
    }

    if (ok) *ok = allOk;
    return allOk;
}
