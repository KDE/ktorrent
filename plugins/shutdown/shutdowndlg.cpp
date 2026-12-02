/*
    SPDX-FileCopyrightText: 2009 Joris Guisson <joris.guisson@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "shutdowndlg.h"

#include <KConfigGroup>
#include <QVBoxLayout>

#include "powermanagement_interface.h"
#include "shutdowntorrentmodel.h"

namespace kt
{
ShutdownDlg::ShutdownDlg(ShutdownRuleSet *rules, CoreInterface *core, QWidget *parent)
    : QDialog(parent)
    , rules(rules)
{
    setupUi(this);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &ShutdownDlg::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &ShutdownDlg::reject);
    setWindowTitle(i18nc("@title:window", "Configure Shutdown"));
    model = new ShutdownTorrentModel(core, this);

    m_action->addItem(QIcon::fromTheme(QStringLiteral("window-close")), i18n("Quit KTorrent"), QUIT_APP);
    m_action->addItem(QIcon::fromTheme(QStringLiteral("system-shutdown")), i18n("Shutdown"), SHUTDOWN);
    m_action->addItem(QIcon::fromTheme(QStringLiteral("system-lock-screen")), i18n("Lock"), LOCK);

    org::freedesktop::PowerManagement powerManagement(QStringLiteral("org.freedesktop.PowerManagement"),
                                                      QStringLiteral("/org/freedesktop/PowerManagement"),
                                                      QDBusConnection::sessionBus());

    auto pendingSuspendReply = powerManagement.CanSuspend();
    pendingSuspendReply.waitForFinished();
    if (!pendingSuspendReply.isError()) {
        if (pendingSuspendReply.value()) {
            m_action->addItem(QIcon::fromTheme(QStringLiteral("system-suspend")), i18n("Sleep (suspend to RAM)"), SUSPEND_TO_RAM);
        }
    }

    auto pendingHibernateReply = powerManagement.CanHibernate();
    pendingHibernateReply.waitForFinished();
    if (!pendingHibernateReply.isError()) {
        if (pendingHibernateReply.value()) {
            m_action->addItem(QIcon::fromTheme(QStringLiteral("system-suspend-hibernate")), i18n("Hibernate (suspend to disk)"), SUSPEND_TO_DISK);
        }
    }

    m_time_to_execute->addItem(i18n("When all torrents finish downloading"));
    m_time_to_execute->addItem(i18n("When all torrents finish seeding"));
    m_time_to_execute->addItem(i18n("When the events below happen"));
    m_all_rules_must_be_hit->setChecked(rules->allRulesMustBeHit());

    connect(m_time_to_execute, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged), this, &ShutdownDlg::timeToExecuteChanged);
    m_torrent_list->setEnabled(false);
    m_torrent_list->setModel(model);
    m_torrent_list->setRootIsDecorated(false);
    m_torrent_list->setItemDelegateForColumn(1, new ShutdownTorrentDelegate(this));

    for (int i = 0; i < rules->count(); i++) {
        const ShutdownRule &r = rules->rule(i);
        if (r.target == ALL_TORRENTS) {
            m_action->setCurrentIndex(actionToIndex(r.action));
            m_time_to_execute->setCurrentIndex(r.trigger == DOWNLOADING_COMPLETED ? 0 : 1);
        } else {
            m_action->setCurrentIndex(actionToIndex(r.action));
            m_time_to_execute->setCurrentIndex(2);
            model->addRule(r);
        }
    }

    m_all_rules_must_be_hit->setEnabled(m_time_to_execute->currentIndex() == 2);
}

ShutdownDlg::~ShutdownDlg()
{
}

void ShutdownDlg::accept()
{
    rules->setAllRulesMustBeHit(m_all_rules_must_be_hit->isChecked());
    if (m_time_to_execute->currentIndex() == 2) {
        model->applyRules(indexToAction(m_action->currentIndex()), rules);
    } else {
        rules->clear();
        const Trigger trigger = m_time_to_execute->currentIndex() == 0 ? DOWNLOADING_COMPLETED : SEEDING_COMPLETED;
        rules->addRule(indexToAction(m_action->currentIndex()), ALL_TORRENTS, trigger);
    }
    QDialog::accept();
}

void ShutdownDlg::reject()
{
    QDialog::reject();
}

void ShutdownDlg::timeToExecuteChanged(int idx)
{
    m_torrent_list->setEnabled(idx == 2);
    m_all_rules_must_be_hit->setEnabled(idx == 2);
}

kt::Action ShutdownDlg::indexToAction(int idx)
{
    const int suspend_to_ram = m_action->findData(SUSPEND_TO_RAM);
    const int suspend_to_disk = m_action->findData(SUSPEND_TO_DISK);

    if (idx == 0) {
        return QUIT_APP;
    } else if (idx == 1) {
        return SHUTDOWN;
    } else if (idx == 2) {
        return LOCK;
    } else if (idx == suspend_to_ram) {
        return SUSPEND_TO_RAM;
    } else if (idx == suspend_to_disk) {
        return SUSPEND_TO_DISK;
    } else {
        return QUIT_APP;
    }
}

int ShutdownDlg::actionToIndex(Action act)
{
    const int suspend_to_ram = m_action->findData(SUSPEND_TO_RAM);
    const int suspend_to_disk = m_action->findData(SUSPEND_TO_DISK);

    switch (act) {
    case QUIT_APP:
        return 0;
    case SHUTDOWN:
        return 1;
    case LOCK:
        return 2;
    case SUSPEND_TO_RAM:
        return suspend_to_ram;
    case SUSPEND_TO_DISK:
        return suspend_to_disk;
    default:
        return -1;
    }
}

}

#include "moc_shutdowndlg.cpp"
