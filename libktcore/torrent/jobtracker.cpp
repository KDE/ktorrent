/*
    SPDX-FileCopyrightText: 2010 Joris Guisson <joris.guisson@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "jobtracker.h"
#include "basicjobprogresswidget.h"

namespace kt
{
JobTracker::JobTracker(QObject *parent)
    : KJobTrackerInterface(parent)
{
    bt::Job::setJobTracker(this);
}

JobTracker::~JobTracker()
{
    bt::Job::setJobTracker(nullptr);
}

void JobTracker::registerJob(KJob *job)
{
    bt::Job *j = dynamic_cast<bt::Job *>(job);
    if (!j) {
        return;
    }

    KJobTrackerInterface::registerJob(job);
    jobRegistered(j);
}

void JobTracker::unregisterJob(KJob *job)
{
    bt::Job *j = dynamic_cast<bt::Job *>(job);
    if (!j) {
        return;
    }

    KJobTrackerInterface::unregisterJob(job);
    jobUnregistered(j);
    widgets.remove(j);
}

JobProgressWidget *JobTracker::createJobWidget(bt::Job *job)
{
    JobProgressWidget *p = new BasicJobProgressWidget(job, nullptr);
    widgets[job] = p;
    return p;
}

void JobTracker::finished(KJob *job)
{
    KJobTrackerInterface::finished(job);
}

void JobTracker::suspended(KJob *job)
{
    KJobTrackerInterface::suspended(job);
}

void JobTracker::resumed(KJob *job)
{
    KJobTrackerInterface::resumed(job);
}

void JobTracker::description(KJob *job, const QString &title, const std::pair<QString, QString> &field1, const std::pair<QString, QString> &field2)
{
    bt::Job *j = dynamic_cast<bt::Job *>(job);
    if (!j) {
        return;
    }

    const ActiveJobs::iterator i = widgets.find(j);
    if (i != widgets.end()) {
        i.value()->description(title, field1, field2);
    }
}

void JobTracker::infoMessage(KJob *job, const QString &message)
{
    bt::Job *j = dynamic_cast<bt::Job *>(job);
    if (!j) {
        return;
    }

    const ActiveJobs::iterator i = widgets.find(j);
    if (i != widgets.end()) {
        i.value()->infoMessage(message);
    }
}

void JobTracker::warning(KJob *job, const QString &message)
{
    bt::Job *j = dynamic_cast<bt::Job *>(job);
    if (!j) {
        return;
    }

    const ActiveJobs::iterator i = widgets.find(j);
    if (i != widgets.end()) {
        i.value()->warning(message);
    }
}

void JobTracker::totalAmount(KJob *job, KJob::Unit unit, qulonglong amount)
{
    bt::Job *j = dynamic_cast<bt::Job *>(job);
    if (!j) {
        return;
    }

    const ActiveJobs::iterator i = widgets.find(j);
    if (i != widgets.end()) {
        i.value()->totalAmount(unit, amount);
    }
}

void JobTracker::processedAmount(KJob *job, KJob::Unit unit, qulonglong amount)
{
    bt::Job *j = dynamic_cast<bt::Job *>(job);
    if (!j) {
        return;
    }

    const ActiveJobs::iterator i = widgets.find(j);
    if (i != widgets.end()) {
        i.value()->processedAmount(unit, amount);
    }
}

void JobTracker::percent(KJob *job, long unsigned int percent)
{
    bt::Job *j = dynamic_cast<bt::Job *>(job);
    if (!j) {
        return;
    }

    const ActiveJobs::iterator i = widgets.find(j);
    if (i != widgets.end()) {
        i.value()->percent(percent);
    }
}

void JobTracker::speed(KJob *job, long unsigned int value)
{
    bt::Job *j = dynamic_cast<bt::Job *>(job);
    if (!j) {
        return;
    }

    const ActiveJobs::iterator i = widgets.find(j);
    if (i != widgets.end()) {
        i.value()->speed(value);
    }
}
}

#include "moc_jobtracker.cpp"
