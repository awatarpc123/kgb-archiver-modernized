#include "progressdialog.h"
#include "theme.h"
#include "util.h"
#include <QComboBox>
#include <QFileInfo>
#include <QFontMetrics>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QTimer>
#include <QStyle>
#include <QVBoxLayout>

static QLabel *valueLabel(const QString &t = QString())
{
    QLabel *l = new QLabel(t);
    l->setObjectName(QStringLiteral("statValue"));
    l->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    return l;
}

ProgressDialog::ProgressDialog(const kgbeng::JobSpec &spec, QWidget *parent)
    : QDialog(parent), m_spec(spec), m_timer(new QTimer(this))
{
    setWindowTitle(verbing().arg(QStringLiteral("0.0")));
    setMinimumWidth(460);
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 14, 16, 14);
    root->setSpacing(10);

    auto *gFile = new QGroupBox(tr("Current file"));
    auto *l1 = new QVBoxLayout(gFile);
    l1->setContentsMargins(0, 0, 0, 0);
    m_file = new QLabel(QStringLiteral(" "));
    m_file->setMinimumWidth(380);
    l1->addWidget(m_file);
    root->addWidget(gFile);

    auto *gCur = new QGroupBox(tr("Progress of the current file"));
    auto *l2 = new QVBoxLayout(gCur);
    l2->setContentsMargins(0, 0, 0, 0);
    m_fileBar = new QProgressBar;
    m_fileBar->setRange(0, 1000);
    m_fileBar->setTextVisible(false);
    l2->addWidget(m_fileBar);
    root->addWidget(gCur);

    auto *gTot = new QGroupBox(tr("Total progress"));
    auto *l3 = new QVBoxLayout(gTot);
    l3->setContentsMargins(0, 0, 0, 0);
    m_totalBar = new QProgressBar;
    m_totalBar->setRange(0, 1000);
    m_totalBar->setTextVisible(false);
    l3->addWidget(m_totalBar);
    root->addWidget(gTot);

    auto *gStat = new QGroupBox(tr("Statistics"));
    auto *g = new QGridLayout(gStat);
    g->setContentsMargins(0, 0, 0, 0);
    g->setHorizontalSpacing(12);
    g->setVerticalSpacing(8);
    bool create = spec.kind == kgbeng::JobSpec::Create;
    m_sizeCaption = new QLabel(create ? tr("Size before compression:") : tr("Size of the files:"));
    m_projectedCaption = new QLabel(create ? tr("Projected archive size:") : tr("Archive size:"));
    QLabel *ratioCaption = new QLabel(tr("Compression ratio:"));
    QLabel *timeCaption = new QLabel(tr("Time:"));
    QLabel *remCaption = new QLabel(tr("Remaining time:"));
    m_size = valueLabel();
    m_projected = valueLabel();
    m_ratio = valueLabel();
    m_time = valueLabel(QStringLiteral("00:00:00"));
    m_remaining = valueLabel(QStringLiteral("--:--:--"));
    QLabel *caps[] = {m_sizeCaption, m_projectedCaption, ratioCaption, timeCaption, remCaption};
    QLabel *vals[] = {m_size, m_projected, m_ratio, m_time, m_remaining};
    for (int i = 0; i < 5; i++) {
        g->addWidget(caps[i], i, 0);
        g->addWidget(vals[i], i, 1);
    }
    g->setColumnStretch(0, 1);
    root->addWidget(gStat);

    m_resultLabel = new QLabel;
    m_resultLabel->setWordWrap(true);
    m_resultLabel->setVisible(false);
    m_resultLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    root->addWidget(m_resultLabel);
    m_details = new QPlainTextEdit;
    m_details->setReadOnly(true);
    m_details->setMaximumHeight(90);
    m_details->setVisible(false);
    root->addWidget(m_details);

    auto *row = new QHBoxLayout;
    row->addWidget(new QLabel(tr("Priority:")));
    m_priority = new QComboBox;
    m_priority->addItems({tr("High"), tr("Above normal"), tr("Normal"), tr("Below normal"), tr("Low")});
    m_priority->setToolTip(tr("Uses the nice value of the system; a higher priority than normal needs privileges."));
    static const int nices[5] = {-10, -5, 0, 5, 15};
    int idx = 2;
    for (int i = 0; i < 5; i++)
        if (nices[i] == spec.nice)
            idx = i;
    m_priority->setCurrentIndex(idx);
    row->addWidget(m_priority, 1);
    row->addStretch(1);
    m_cancel = new QPushButton(tr("Cancel"));
    m_cancel->setDefault(true);
    row->addWidget(m_cancel);
    root->addLayout(row);

    connect(m_cancel, &QPushButton::clicked, this, [this]() {
        if (m_finished)
            accept();
        else
            cancelJob();
    });
    connect(m_priority, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ProgressDialog::onPriority);
    connect(m_timer, &QTimer::timeout, this, &ProgressDialog::poll);
    m_timer->setInterval(100);
}

ProgressDialog::~ProgressDialog()
{
    if (m_job && !m_job->finished()) {
        m_job->cancel();
        m_job->wait();
    }
}

QString ProgressDialog::verbing() const
{
    switch (m_spec.kind) {
    case kgbeng::JobSpec::Create: return tr("%1% compression...");
    case kgbeng::JobSpec::Extract: return tr("%1% extraction...");
    case kgbeng::JobSpec::Test: break;
    }
    return tr("%1% testing...");
}

void ProgressDialog::showEvent(QShowEvent *e)
{
    QDialog::showEvent(e);
    if (!m_started && !m_finished)
        QTimer::singleShot(0, this, [this]() { startJob(); });
}

bool ProgressDialog::startJob()
{
    if (m_started)
        return true;
    m_job.reset(new kgbeng::Job(m_spec));
    if (!m_job->start()) {
        m_job.reset();
        return false;
    }
    m_started = true;
    m_timer->start();
    return true;
}

void ProgressDialog::cancelJob()
{
    if (!m_job || m_finished)
        return;
    m_cancelRequested = true;
    m_job->cancel();
    m_cancel->setEnabled(false);
    m_cancel->setText(tr("Cancelling..."));
}

void ProgressDialog::onPriority(int index)
{
    static const int nices[5] = {-10, -5, 0, 5, 15};
    if (m_job && !m_finished && index >= 0 && index < 5)
        m_job->setNice(nices[index]);
}

void ProgressDialog::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape) {
        if (m_finished || !m_started)
            reject();
        else
            cancelJob();
        return;
    }
    QDialog::keyPressEvent(e);
}

void ProgressDialog::closeEvent(QCloseEvent *e)
{
    if (m_started && !m_finished) {
        cancelJob();
        e->ignore();
        return;
    }
    QDialog::closeEvent(e);
}

void ProgressDialog::poll()
{
    if (!m_job)
        return;
    kgbeng::Progress p = m_job->progress();
    update(p);
    if (p.finished)
        finish(p);
}

static QString elided(QLabel *l, const QString &text)
{
    QFontMetrics fm(l->font());
    return fm.elidedText(text, Qt::ElideMiddle, qMax(200, l->width() - 4));
}

void ProgressDialog::update(const kgbeng::Progress &p)
{
    m_last = p;
    double total = p.totalBytes ? (double)p.totalBytes : 1.0;
    double frac = qBound(0.0, p.doneBytes / total, 1.0);
    if (p.finished && p.result == 0)
        frac = 1.0;
    m_totalBar->setValue(int(frac * 1000));
    double fileFrac = p.fileSize ? qBound(0.0, (double)p.fileDone / (double)p.fileSize, 1.0) : 0.0;
    if (p.finished && p.result == 0)
        fileFrac = 1.0;
    m_fileBar->setValue(int(fileFrac * 1000));
    setWindowTitle(verbing().arg(QLocale().toString(frac * 100.0, 'f', 1)));
    if (!p.currentFile.empty())
        m_file->setText(elided(m_file, QString::fromStdString(p.currentFile)));
    else if (!p.finished)
        m_file->setText(m_spec.kind == kgbeng::JobSpec::Create ? tr("Preparing...") : tr("Reading the archive..."));

    bool create = m_spec.kind == kgbeng::JobSpec::Create;
    m_size->setText(p.totalBytes > 1 || p.doneBytes ? Util::formatSize(p.totalBytes) : QStringLiteral("--"));
    quint64 archiveBytes = p.compressedBytes;
    if (!create)
        archiveBytes = (quint64)QFileInfo(QString::fromStdString(m_spec.archive)).size();
    if (create) {
        if (p.finished && p.result == 0)
            m_projected->setText(Util::formatSize(archiveBytes));
        else if (p.doneBytes > 0 && archiveBytes > 0)
            m_projected->setText(Util::formatSize((quint64)((long double)archiveBytes * (long double)p.totalBytes / (long double)p.doneBytes)));
        else
            m_projected->setText(QStringLiteral("--"));
        if (p.doneBytes > 0 && archiveBytes > 0)
            m_ratio->setText(QLocale().toString((double)archiveBytes * 100.0 / (double)p.doneBytes, 'f', 1) + QLatin1Char('%'));
        else
            m_ratio->setText(QStringLiteral("--"));
    } else {
        m_projected->setText(Util::formatSize(archiveBytes));
        quint64 t = p.totalBytes > 1 ? p.totalBytes : 0;
        m_ratio->setText(t ? QLocale().toString((double)archiveBytes * 100.0 / (double)t, 'f', 1) + QLatin1Char('%') : QStringLiteral("--"));
    }
    m_time->setText(Util::formatDuration((qint64)p.elapsed));
    if (p.finished)
        m_remaining->setText(Util::formatDuration(0));
    else if (p.doneBytes > 0 && p.elapsed > 0.2)
        m_remaining->setText(Util::formatDuration((qint64)(p.elapsed * (double)(p.totalBytes - qMin(p.totalBytes, p.doneBytes)) / (double)p.doneBytes)));
    else
        m_remaining->setText(Util::formatDuration(-1));
}

void ProgressDialog::finish(const kgbeng::Progress &p)
{
    m_timer->stop();
    m_finished = true;
    m_result = p.result;
    update(p);
    m_priority->setEnabled(false);
    m_cancel->setEnabled(true);
    m_cancel->setText(tr("Close"));
    QString text;
    bool ok = m_result == 0;
    bool create = m_spec.kind == kgbeng::JobSpec::Create;
    if (ok) {
        if (create)
            text = tr("Archive created. Size: %1, ratio: %2%, time: %3.")
                       .arg(Util::formatSize(p.compressedBytes), QLocale().toString(p.doneBytes ? (double)p.compressedBytes * 100.0 / (double)p.totalBytes : 0.0, 'f', 1),
                            Util::formatDuration((qint64)p.elapsed));
        else if (m_spec.kind == kgbeng::JobSpec::Extract)
            text = tr("Extracted to: %1").arg(QString::fromStdString(m_spec.destDir)) + QStringLiteral("\n") + tr("Decompression time: %1").arg(Util::formatDuration((qint64)p.elapsed));
        else
            text = tr("No errors found in the archive %1").arg(QFileInfo(QString::fromStdString(m_spec.archive)).fileName());
        if (!m_note.isEmpty())
            text += QStringLiteral("\n") + m_note;
        m_resultLabel->setObjectName(QStringLiteral("statLabel"));
        setWindowTitle(create ? tr("Compression finished!") : (m_spec.kind == kgbeng::JobSpec::Extract ? tr("Decompression finished!") : tr("Testing finished!")));
    } else {
        text = Util::errorText(m_result, QString::fromStdString(p.detail));
        m_resultLabel->setObjectName(m_result == kgbeng::ErrCancelled ? QStringLiteral("warn") : QStringLiteral("err"));
        if (m_result == kgbeng::ErrCancelled)
            setWindowTitle(tr("Cancelled"));
        else
            setWindowTitle(tr("Error"));
    }
    m_resultLabel->setText(text);
    m_resultLabel->setVisible(true);
    m_resultLabel->style()->unpolish(m_resultLabel);
    m_resultLabel->style()->polish(m_resultLabel);
    if (!p.skippedPaths.empty()) {
        QStringList lines;
        for (const std::string &s : p.skippedPaths)
            lines << QString::fromStdString(s);
        m_details->setPlainText(tr("%1 item(s) could not be read and were left out of the archive:").arg(lines.size()) + QStringLiteral("\n") + lines.join(QLatin1Char('\n')));
        m_details->setVisible(true);
    }
    emit jobFinished(m_result);
    if (m_cancelRequested || m_result == kgbeng::ErrCancelled) {
        reject();
    } else if (ok && m_autoClose && p.skippedPaths.empty()) {
        accept();
    }
}

void ProgressDialog::showDemo(const kgbeng::Progress &p, bool finished, int result)
{
    m_started = true;
    m_priority->setEnabled(!finished);
    if (finished) {
        m_last = p;
        m_finished = true;
        m_result = result;
        update(p);
    } else {
        update(p);
    }
    if (finished) {
        QString text;
        m_result = result;
        m_cancel->setText(tr("Close"));
        if (result == 0) {
            text = tr("Archive created. Size: %1, ratio: %2%, time: %3.")
                       .arg(Util::formatSize(p.compressedBytes), QLocale().toString((double)p.compressedBytes * 100.0 / (double)qMax<quint64>(1, p.totalBytes), 'f', 1),
                            Util::formatDuration((qint64)p.elapsed));
        } else {
            text = Util::errorText(result, QString::fromStdString(p.detail));
            m_resultLabel->setObjectName(QStringLiteral("err"));
        }
        m_resultLabel->setText(text);
        m_resultLabel->setVisible(true);
    }
}
