// progressdialog.h - the window that runs and shows an archive job (like the progress window of kgb2compressor.exe):
// current file, progress of the file and of the whole job, statistics, priority, Cancel.
// The engine runs in a worker thread; this window only polls its status with a timer and never blocks.
#pragma once
#include <QDialog>
#include <memory>
#include "engine.h"

class QLabel;
class QProgressBar;
class QComboBox;
class QPushButton;
class QPlainTextEdit;
class QTimer;

class ProgressDialog : public QDialog {
    Q_OBJECT
public:
    explicit ProgressDialog(const kgbeng::JobSpec &spec, QWidget *parent = nullptr);
    ~ProgressDialog() override;

    // close the window by itself when the job succeeded
    void setAutoClose(bool on) { m_autoClose = on; }
    // starts the job (also done by exec() / show()); false when another job is running
    bool startJob();
    bool isFinished() const { return m_finished; }
    int jobResult() const { return m_result; }
    bool wasCancelled() const { return m_cancelRequested; }
    const kgbeng::Progress &lastProgress() const { return m_last; }
    // text shown when the job succeeded (the extraction destination is added by the caller)
    void setSuccessNote(const QString &s) { m_note = s; }

    // for tests and the screenshot harness: fills the window with fixed values instead of running a job
    void showDemo(const kgbeng::Progress &p, bool finished, int result);

public slots:
    void cancelJob();

signals:
    void jobFinished(int result);

protected:
    void showEvent(QShowEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

private slots:
    void poll();
    void onPriority(int index);

private:
    void update(const kgbeng::Progress &p);
    void finish(const kgbeng::Progress &p);
    QString verbing() const;

    kgbeng::JobSpec m_spec;
    std::unique_ptr<kgbeng::Job> m_job;
    QTimer *m_timer;
    QLabel *m_file;
    QProgressBar *m_fileBar, *m_totalBar;
    QLabel *m_size, *m_projected, *m_ratio, *m_time, *m_remaining, *m_projectedCaption, *m_sizeCaption;
    QComboBox *m_priority;
    QPushButton *m_cancel;
    QLabel *m_resultLabel;
    QPlainTextEdit *m_details;
    bool m_autoClose = false, m_finished = false, m_cancelRequested = false, m_started = false;
    int m_result = 0;
    kgbeng::Progress m_last;
    QString m_note;
};
