// Functional tests of kgb-archiver (run by ctest, offscreen). They drive the real windows and the engine, and check
// the results against the command line program "kgb" in both directions (archives made by the GUI are read by the CLI
// and the other way round, the extracted files are compared by SHA-256).
#include <QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QLineEdit>
#include <QMessageBox>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QRadioButton>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <QTimer>
#include <random>
#include "dialogs.h"
#include "engine.h"
#include "extractdialog.h"
#include "mainwindow.h"
#include "newarchivedialog.h"
#include "operations.h"
#include "progressdialog.h"
#include "theme.h"
#include "util.h"

#ifndef KGB_CLI
#define KGB_CLI "kgb"
#endif

using namespace kgbeng;

namespace {

QByteArray randomBytes(size_t n, unsigned seed)
{
    std::mt19937 g(seed);
    QByteArray b(int(n), 0);
    for (int i = 0; i < b.size(); i++)
        b[i] = char(g());
    return b;
}

QByteArray textData(int lines, int seed)
{
    QByteArray b;
    for (int i = 0; i < lines; i++)
        b += "line " + QByteArray::number(i * 7 + seed) + ": the quick brown fox jumps over the lazy dog, again and again\n";
    return b;
}

void writeFile(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY2(f.open(QIODevice::WriteOnly), qPrintable(path));
    f.write(data);
}

// relative path -> sha256 of every file below dir
QMap<QString, QByteArray> hashes(const QString &dir)
{
    QMap<QString, QByteArray> m;
    QDirIterator it(dir, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    QDir base(dir);
    while (it.hasNext()) {
        QString p = it.next();
        QFile f(p);
        if (!f.open(QIODevice::ReadOnly))
            continue;
        m[base.relativeFilePath(p)] = QCryptographicHash::hash(f.readAll(), QCryptographicHash::Sha256).toHex();
    }
    return m;
}

struct Cli {
    int rc = -1;
    QString out;
};

Cli runCli(const QStringList &args, const QString &workDir)
{
    QProcess p;
    p.setWorkingDirectory(workDir);
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(QStringLiteral(KGB_CLI), args);
    Cli c;
    if (!p.waitForFinished(600000)) {
        p.kill();
        c.out = QStringLiteral("timeout");
        return c;
    }
    c.rc = p.exitCode();
    c.out = QString::fromLocal8Bit(p.readAll());
    return c;
}

// the active modal window, as soon as there is one
QWidget *waitModal(int ms = 5000)
{
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) {
        if (QWidget *m = QApplication::activeModalWidget())
            return m;
        QTest::qWait(20);
    }
    return nullptr;
}

QPushButton *buttonWithText(QWidget *w, const QString &text)
{
    for (QPushButton *b : w->findChildren<QPushButton *>())
        if (b->text() == text)
            return b;
    return nullptr;
}

// runs "fn" shortly after the event loop of a modal window started
void later(const std::function<void()> &fn, int ms = 100)
{
    QTimer::singleShot(ms, qApp, fn);
}

}	// namespace

class TstGui : public QObject {
    Q_OBJECT
private:
    QTemporaryDir m_tmp;
    QString m_data;		// the test files
    QString m_work;		// scratch directory
    int m_counter = 0;
    QPointer<QWidget> m_lastModal;
    int m_modalTicks = 0;
    int m_strays = 0;

    QString fresh(const QString &name)
    {
        QString d = m_work + QStringLiteral("/") + name + QString::number(m_counter++);
        QDir().mkpath(d);
        return d;
    }

    // creates an archive through the "New archive" window and the progress window
    int guiCreate(const QString &archive, int algo, int level, bool compat, const QString &password, const QStringList &inputs = QStringList())
    {
        NewArchiveDialog dlg(inputs.isEmpty() ? QStringList{m_data} : inputs, archive);
        dlg.setAlgorithm(algo);
        dlg.setLevel(level);
        dlg.setCompat(compat);
        dlg.setThreads(1);
        dlg.setPassword(password, password);
        if (!dlg.validate())
            return -999;
        JobSpec s = dlg.spec();
        return Ops::create(nullptr, s, true, false);
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_tmp.isValid());
        qputenv("KGB_CONFIG_DIR", (m_tmp.path() + QStringLiteral("/config")).toUtf8());
        qputenv("HOME", (m_tmp.path() + QStringLiteral("/home")).toUtf8());
        Theme::instance().setMode(Theme::Light);
        // a window that nobody answers would block the test for ever: close it after a while and count it as a failure
        auto *wd = new QTimer(this);
        connect(wd, &QTimer::timeout, this, [this]() {
            QWidget *m = QApplication::activeModalWidget();
            if (m && m == m_lastModal) {
                if (++m_modalTicks >= 15) {
                    qWarning("stray modal window closed: %s", m->metaObject()->className());
                    m_strays++;
                    if (QDialog *d = qobject_cast<QDialog *>(m))
                        d->done(0);
                    else
                        m->close();
                    m_modalTicks = 0;
                }
            } else {
                m_modalTicks = 0;
            }
            m_lastModal = m;
        });
        wd->start(1000);
        Util::settings().setValue(QStringLiteral("General/saveLayout"), false);
        m_work = m_tmp.path() + QStringLiteral("/work");
        m_data = m_tmp.path() + QStringLiteral("/data");
        writeFile(m_data + "/readme.txt", textData(200, 1));
        writeFile(m_data + "/docs/manual.txt", textData(300, 2));
        writeFile(m_data + "/docs/notes/todo.md", textData(30, 3));
        writeFile(m_data + "/bin/random.dat", randomBytes(40000, 7));
        writeFile(m_data + "/bin/zeros.dat", QByteArray(30000, '\0'));
        writeFile(m_data + "/zażółć gęślą jaźń.txt", textData(20, 4));
        QDir().mkpath(m_work);
    }

    void formatting()
    {
        QCOMPARE(Util::formatDuration(-1), QStringLiteral("--:--:--"));
        QCOMPARE(Util::formatDuration(0), QStringLiteral("00:00:00"));
        QCOMPARE(Util::formatDuration(3661), QStringLiteral("01:01:01"));
        QCOMPARE(Util::formatDuration(99999LL * 3600 + 3599), QStringLiteral("99999:59:59"));
        QCOMPARE(Util::formatDuration(100000LL * 3600), QStringLiteral(">99999:59:59"));
        QCOMPARE(Util::formatDuration(Q_INT64_C(9000000000000)), QStringLiteral(">99999:59:59"));
        QCOMPARE(Util::formatSize(0), QStringLiteral("0.0B"));
        QCOMPARE(Util::formatSize(1536), QStringLiteral("1.5KB"));
        QCOMPARE(Util::attributesWindows(kgbeng::AttrDirectory, true), QStringLiteral("drw---"));
        QCOMPARE(Util::attributesWindows(kgbeng::AttrArchive, false), QStringLiteral("-rwa--"));
    }

    void newArchiveDialogState()
    {
        NewArchiveDialog dlg({m_data}, m_work + "/x.kgb");
        // SFX and ZIP exist only on Windows
        bool sfxFound = false, zipFound = false;
        for (QCheckBox *c : dlg.findChildren<QCheckBox *>())
            if (c->text().contains(QStringLiteral("self-extracting"))) {
                sfxFound = true;
                QVERIFY(!c->isEnabled());
                QVERIFY(c->toolTip().contains(QStringLiteral("Windows only")));
            }
        for (QRadioButton *r : dlg.findChildren<QRadioButton *>())
            if (r->text() == QLatin1String("ZIP")) {
                zipFound = true;
                QVERIFY(!r->isEnabled());
            }
        QVERIFY(sfxFound);
        QVERIFY(zipFound);
        dlg.setAlgorithm(7);
        dlg.setLevel(3);
        dlg.setThreads(0);
        QVERIFY(!dlg.memoryText().isEmpty());
        dlg.setThreads(2);
        QString two = dlg.memoryText();
        dlg.setThreads(1);
        QVERIFY(two != dlg.memoryText());
        dlg.setCompat(true);
        QVERIFY(!dlg.useV3());
        dlg.setCompat(false);
        QVERIFY(dlg.useV3());
        dlg.setAlgorithm(3);
        QVERIFY(!dlg.useV3());
        dlg.setAlgorithm(9);
        QVERIFY(dlg.useV3());
        QCOMPARE(dlg.spec().algorithm, 9);
        QCOMPARE(dlg.spec().kind, JobSpec::Create);
        // the passwords must match
        dlg.setAlgorithm(7);
        dlg.setPassword(QStringLiteral("abc"), QStringLiteral("abd"));
        later([]() {
            QWidget *m = waitModal();
            QVERIFY(m);
            m->close();
        });
        QVERIFY(!dlg.validate());
    }

    // ---- round trips: GUI creates and extracts, kgb checks and extracts too ----
    void roundTrip_data()
    {
        QTest::addColumn<int>("algo");
        QTest::addColumn<int>("level");
        QTest::addColumn<bool>("compat");
        QTest::addColumn<bool>("password");
        struct { const char *n; int a, l; bool c; } m[] = {
            {"algo0", 0, 0, false}, {"algo3", 3, 1, false}, {"algo7", 7, 0, false}, {"algo7-compat", 7, 0, true}, {"algo8-low", 8, 0, false}, {"algo9", 9, 3, false}};
        for (auto &x : m)
            for (int pw = 0; pw < 2; pw++)
                QTest::newRow(qPrintable(QStringLiteral("%1-%2").arg(QLatin1String(x.n), pw ? QStringLiteral("password") : QStringLiteral("plain")))) << x.a << x.l << x.c << (pw == 1);
    }

    void roundTrip()
    {
        QFETCH(int, algo);
        QFETCH(int, level);
        QFETCH(bool, compat);
        QFETCH(bool, password);
        const QString pw = password ? QStringLiteral("T3st-pass wörd") : QString();
        const QString dir = fresh("rt");
        const QString arch = dir + "/a.kgb";
        const auto want = hashes(m_data);

        // 1. the GUI creates the archive
        QCOMPARE(guiCreate(arch, algo, level, compat, pw), 0);
        QVERIFY(QFileInfo(arch).size() > 0);

        // 2. the GUI opens it and lists it
        Ops::OpenedArchive oa;
        QCOMPARE(Ops::open(nullptr, arch, oa, pw, false), Ops::Opened);
        QVERIFY(oa.info.listAvailable);
        int files = 0;
        for (const Entry &e : oa.info.entries)
            if (!e.isDir)
                files++;
        QCOMPARE(files, want.size());
        QCOMPARE(oa.info.encrypted, password);
        QCOMPARE(oa.info.version, (algo >= 8 || (algo == 7 && !compat)) ? 3 : 2);

        // 3. the GUI tests it
        QCOMPARE(Ops::test(nullptr, oa, true), 0);

        // 4. the GUI extracts it
        ExtractOptions o;
        o.destination = dir + "/gui";
        o.overwrite = ExtractOptions::All;
        o.password = pw;
        QCOMPARE(Ops::extract(nullptr, oa, o, true), 0);
        QCOMPARE(hashes(o.destination + "/data"), want);

        // 5. the CLI tests and extracts the archive made by the GUI
        QStringList base;
        if (password)
            base << QStringLiteral("-P") + pw;
        Cli t = runCli(QStringList(base) << QStringLiteral("-v") << arch, dir);
        QVERIFY2(t.rc == 0, qPrintable(t.out));
        Cli x = runCli(QStringList(base) << QStringLiteral("-d") + dir + "/cli" << arch, dir);
        QVERIFY2(x.rc == 0, qPrintable(x.out));
        QCOMPARE(hashes(dir + "/cli/data"), want);

        // 6. the CLI creates an archive, the GUI reads it
        QStringList args{QStringLiteral("-a%1").arg(algo), QStringLiteral("-m%1").arg(level), QStringLiteral("-t1")};
        if (compat)
            args << QStringLiteral("-c");
        args += base;
        const QString arch2 = dir + "/b.kgb";
        Cli c = runCli(QStringList(args) << arch2 << QStringLiteral("data"), m_tmp.path());
        QVERIFY2(c.rc == 0, qPrintable(c.out));
        // the same engine, the same settings: the two archives have the same size (a legacy codec that kept state from an
        // earlier job in this process would give another result)
        QCOMPARE(QFileInfo(arch2).size(), QFileInfo(arch).size());
        Ops::OpenedArchive ob;
        QCOMPARE(Ops::open(nullptr, arch2, ob, pw, false), Ops::Opened);
        QCOMPARE(Ops::test(nullptr, ob, true), 0);
        ExtractOptions o2 = o;
        o2.destination = dir + "/gui2";
        QCOMPARE(Ops::extract(nullptr, ob, o2, true), 0);
        QCOMPARE(hashes(o2.destination + "/data"), want);
    }

    // the legacy (KGB2) codecs keep state: several jobs in one process must work, in any order
    void legacyJobsInOneProcess()
    {
        const QString dir = fresh("leg");
        Cli c = runCli({QStringLiteral("-a3"), QStringLiteral("-m1"), dir + "/cli.kgb", QStringLiteral("data")}, m_tmp.path());
        QVERIFY2(c.rc == 0, qPrintable(c.out));
        auto runJob = [&](JobSpec::Kind k, const QString &arch, const QString &dest) {
            JobSpec s;
            s.kind = k;
            s.archive = arch.toStdString();
            s.destDir = dest.toStdString();
            Job j(s);
            if (!j.start())
                return -1000;
            j.wait();
            Progress p = j.progress();
            if (p.result != 0)
                qWarning("job %d on %s: result %d, %s", int(k), qPrintable(arch), p.result, p.detail.c_str());
            return p.result;
        };
        QCOMPARE(runJob(JobSpec::Test, dir + "/cli.kgb", QString()), 0);
        QCOMPARE(runJob(JobSpec::Extract, dir + "/cli.kgb", dir + "/x1"), 0);
        QCOMPARE(runJob(JobSpec::Test, dir + "/cli.kgb", QString()), 0);
        QCOMPARE(hashes(dir + "/x1/data"), hashes(m_data));
        // a legacy archive made by the GUI, then tested in the same process
        QCOMPARE(guiCreate(dir + "/gui.kgb", 3, 1, false, QString()), 0);
        QCOMPARE(runJob(JobSpec::Test, dir + "/gui.kgb", QString()), 0);
        QCOMPARE(runJob(JobSpec::Extract, dir + "/gui.kgb", dir + "/x2"), 0);
        QCOMPARE(hashes(dir + "/x2/data"), hashes(m_data));
    }

    // ---- opening ----
    void openAndList()
    {
        const QString dir = fresh("open");
        const QString arch = dir + "/e.kgb";
        QCOMPARE(guiCreate(arch, 7, 0, false, QStringLiteral("secret")), 0);

        // without the password: the list is not available, the user is asked
        later([]() {
            QWidget *m = waitModal();
            QVERIFY(m);
            QVERIFY(qobject_cast<PasswordDialog *>(m));
            m->findChild<QLineEdit *>()->setText(QStringLiteral("secret"));
            buttonWithText(m, QStringLiteral("OK"))->click();
        });
        Ops::OpenedArchive oa;
        QCOMPARE(Ops::open(nullptr, arch, oa, QString(), false), Ops::Opened);
        QVERIFY(oa.info.listAvailable);
        QVERIFY(oa.info.entries.size() >= 6);

        // cancelling the question leaves the archive locked
        later([]() {
            QWidget *m = waitModal();
            QVERIFY(m);
            buttonWithText(m, QStringLiteral("Cancel"))->click();
        });
        Ops::OpenedArchive ob;
        QCOMPARE(Ops::open(nullptr, arch, ob, QString(), false), Ops::Locked);
        QVERIFY(ob.locked);
        QVERIFY(!ob.info.listAvailable);

        // the main window shows the list
        MainWindow w;
        w.show();
        QVERIFY(w.openArchive(arch, QStringLiteral("secret")));
        QVERIFY(w.inArchive());
        QTRY_VERIFY(w.fileList()->allRows().size() >= 2);
        bool sawDocs = false;
        for (const FileRow &r : w.fileList()->allRows())
            if (r.name == QLatin1String("data"))
                sawDocs = true;
        QVERIFY(sawDocs);
        w.goToText(arch + QStringLiteral("/data/docs"));
        bool sawManual = false;
        for (const FileRow &r : w.fileList()->allRows())
            if (r.name == QLatin1String("manual.txt"))
                sawManual = true;
        QVERIFY(sawManual);
        w.showDirectory(m_data);
        QVERIFY(!w.inArchive());
        bool sawReadme = false;
        for (const FileRow &r : w.fileList()->allRows())
            if (r.name == QLatin1String("readme.txt"))
                sawReadme = true;
        QVERIFY(sawReadme);
        w.close();
    }

    void wrongPassword()
    {
        const QString dir = fresh("wp");
        const QString arch = dir + "/w.kgb";
        QCOMPARE(guiCreate(arch, 9, 3, false, QStringLiteral("right")), 0);
        ArchiveInfo info;
        std::string detail;
        int rc = openArchive(arch.toStdString(), "wrong", info, detail);
        QVERIFY2(rc == ErrWrongPassword || rc == ErrAuthFailed, qPrintable(QString::number(rc)));
        // the engine refuses to extract with it, and nothing is left behind
        JobSpec s;
        s.kind = JobSpec::Extract;
        s.archive = arch.toStdString();
        s.destDir = (dir + "/out").toStdString();
        s.password = "wrong";
        Job j(s);
        QVERIFY(j.start());
        j.wait();
        QVERIFY(j.progress().result != 0);
        QVERIFY(hashes(dir + "/out").isEmpty());
        // the GUI: a wrong password given in the dialog is reported and asked again
        auto attempts = std::make_shared<int>(0);
        auto step = std::make_shared<std::function<void()>>();
        *step = [attempts, step]() {
            QWidget *m = QApplication::activeModalWidget();
            if (!m) {
                later(*step, 50);
                return;
            }
            if (PasswordDialog *p = qobject_cast<PasswordDialog *>(m)) {
                ++*attempts;
                p->findChild<QLineEdit *>()->setText(*attempts == 1 ? QStringLiteral("nope") : QStringLiteral("right"));
                buttonWithText(p, QStringLiteral("OK"))->click();
                later(*step, 50);
                return;
            }
        };
        later(*step);
        Ops::OpenedArchive oa;
        QCOMPARE(Ops::open(nullptr, arch, oa, QString(), true), Ops::Opened);
        QVERIFY(*attempts >= 2);
        QCOMPARE(oa.password, QStringLiteral("right"));
    }

    // ---- cancelling ----
    void cancelV3_data()
    {
        QTest::addColumn<int>("algo");
        QTest::addColumn<bool>("compat");
        QTest::newRow("kgb3-paq7") << 7 << false;
        QTest::newRow("kgb3-paq8") << 8 << false;
        QTest::newRow("kgb2-paq7-compat") << 7 << true;
        QTest::newRow("kgb2-paq3") << 3 << false;
    }

    void cancelV3()
    {
        QFETCH(int, algo);
        QFETCH(bool, compat);
        const QString big = m_tmp.path() + "/big";
        if (!QDir(big).exists()) {
            // incompressible data: the compression takes a while
            writeFile(big + "/a.bin", randomBytes(6 * 1024 * 1024, 11));
            writeFile(big + "/b.bin", randomBytes(6 * 1024 * 1024, 12));
        }
        const QString dir = fresh("cancel");
        const QString arch = dir + "/c.kgb";
        JobSpec s;
        s.kind = JobSpec::Create;
        s.archive = arch.toStdString();
        s.inputs = {big.toStdString()};
        s.algorithm = algo;
        s.mode = algo == 8 ? 0 : 2;
        s.compat = compat;
        s.threads = 1;
        Job j(s);
        QVERIFY(j.start());
        QElapsedTimer t;
        t.start();
        // wait until it really runs, then cancel
        while (t.elapsed() < 20000 && j.progress().doneBytes == 0 && !j.finished())
            QTest::qWait(20);
        QTest::qWait(150);
        QVERIFY2(!j.finished(), "the compression finished before it could be cancelled (test data too small)");
        QElapsedTimer ct;
        ct.start();
        j.cancel();
        while (!j.finished() && ct.elapsed() < 60000)
            QTest::qWait(20);
        QVERIFY2(j.finished(), "the job did not stop after Cancel");
        QCOMPARE(j.progress().result, int(ErrCancelled));
        QVERIFY2(!QFileInfo::exists(arch), "the partial archive was not removed");
        j.wait();
        // the engine is usable again afterwards
        QVERIFY(!Job::busy());
        const QString ok = dir + "/ok.kgb";
        QCOMPARE(guiCreate(ok, 0, 0, false, QString(), {m_data + "/readme.txt"}), 0);
    }

    void cancelThroughDialog()
    {
        const QString big = m_tmp.path() + "/big";
        if (!QDir(big).exists()) {
            writeFile(big + "/a.bin", randomBytes(6 * 1024 * 1024, 11));
            writeFile(big + "/b.bin", randomBytes(6 * 1024 * 1024, 12));
        }
        const QString dir = fresh("cancelui");
        const QString arch = dir + "/c.kgb";
        JobSpec s;
        s.kind = JobSpec::Create;
        s.archive = arch.toStdString();
        s.inputs = {big.toStdString()};
        s.algorithm = 7;
        s.mode = 2;
        s.threads = 1;
        later([]() {
            QWidget *m = waitModal();
            QVERIFY(m);
            QVERIFY(qobject_cast<ProgressDialog *>(m));
            QTest::qWait(400);
            buttonWithText(m, QStringLiteral("Cancel"))->click();
        });
        int rc = Ops::create(nullptr, s, true, false);
        QVERIFY(rc == ErrCancelled);
        QVERIFY(!QFileInfo::exists(arch));
    }

    // input larger than the free space: the question comes first, "No" is the default and nothing is written
    void freeSpaceQuestion()
    {
        const QString dir = fresh("freespace");
        QFile huge(dir + "/huge.bin");
        QVERIFY(huge.open(QIODevice::WriteOnly));
        const qint64 size = QStorageInfo(dir).bytesAvailable() + (qint64(20) << 30);
        if (!huge.resize(size))		// a sparse file, takes no space
            QSKIP("the file system cannot make a sparse file this large");
        huge.close();
        JobSpec s;
        s.kind = JobSpec::Create;
        s.archive = (dir + "/h.kgb").toStdString();
        s.inputs = {huge.fileName().toStdString()};
        bool asked = false;
        later([&asked]() {
            auto *box = qobject_cast<QMessageBox *>(waitModal());
            QVERIFY(box);
            asked = box->text().contains(QStringLiteral("free"));
            QVERIFY(box->defaultButton() == box->button(QMessageBox::No));
            box->button(QMessageBox::No)->click();
        });
        QCOMPARE(Ops::create(nullptr, s, true, false), int(ErrCancelled));
        QVERIFY(asked);
        QVERIFY(!QFileInfo::exists(dir + "/h.kgb"));
    }

    // ---- what happens with files that exist ----
    void overwritePolicies()
    {
        const QString dir = fresh("ow");
        const QString arch = dir + "/o.kgb";
        QCOMPARE(guiCreate(arch, 9, 3, false, QString()), 0);
        Ops::OpenedArchive oa;
        QCOMPARE(Ops::open(nullptr, arch, oa, QString(), false), Ops::Opened);
        const auto want = hashes(m_data);
        auto prepare = [&](const QString &dest) {
            QDir(dest).removeRecursively();
            writeFile(dest + "/data/readme.txt", QByteArray("old readme"));
            writeFile(dest + "/data/docs/manual.txt", QByteArray("old manual"));
        };
        auto content = [](const QString &p) {
            QFile f(p);
            f.open(QIODevice::ReadOnly);
            return f.readAll();
        };
        ExtractOptions o;
        o.overwrite = ExtractOptions::Never;
        o.destination = dir + "/never";
        prepare(o.destination);
        QCOMPARE(Ops::extract(nullptr, oa, o, true), 0);
        QCOMPARE(content(o.destination + "/data/readme.txt"), QByteArray("old readme"));
        QCOMPARE(content(o.destination + "/data/docs/manual.txt"), QByteArray("old manual"));
        QVERIFY(QFileInfo::exists(o.destination + "/data/docs/notes/todo.md"));	// the others are extracted

        o.overwrite = ExtractOptions::All;
        o.destination = dir + "/all";
        prepare(o.destination);
        QCOMPARE(Ops::extract(nullptr, oa, o, true), 0);
        QCOMPARE(hashes(o.destination + "/data"), want);

        // "ask": no for the first file, yes for the second, the dialog shows both
        o.overwrite = ExtractOptions::Ask;
        o.destination = dir + "/ask";
        prepare(o.destination);
        auto answers = std::make_shared<QStringList>(QStringList{QStringLiteral("No"), QStringLiteral("Yes")});
        auto step = std::make_shared<std::function<void()>>();
        *step = [answers, step]() {
            QWidget *m = QApplication::activeModalWidget();
            if (m && qobject_cast<OverwriteDialog *>(m) && !answers->isEmpty()) {
                QString a = answers->takeFirst();
                QPushButton *b = buttonWithText(m, a);
                QVERIFY(b);
                b->click();
            }
            if (!answers->isEmpty())
                later(*step, 50);
        };
        later(*step);
        QCOMPARE(Ops::extract(nullptr, oa, o, true), 0);
        QVERIFY(answers->isEmpty());
        // which file was refused depends on the order of the archive: exactly one of the two stayed old
        int old = 0;
        old += content(o.destination + "/data/readme.txt") == QByteArray("old readme");
        old += content(o.destination + "/data/docs/manual.txt") == QByteArray("old manual");
        QCOMPARE(old, 1);

        // "ask" with "yes to all"
        o.destination = dir + "/askall";
        prepare(o.destination);
        auto once = std::make_shared<bool>(false);
        auto step2 = std::make_shared<std::function<void()>>();
        *step2 = [once, step2]() {
            QWidget *m = QApplication::activeModalWidget();
            if (m && qobject_cast<OverwriteDialog *>(m)) {
                *once = true;
                buttonWithText(m, QStringLiteral("Yes to all"))->click();
                return;
            }
            if (!*once)
                later(*step2, 50);
        };
        later(*step2);
        QCOMPARE(Ops::extract(nullptr, oa, o, true), 0);
        QCOMPARE(hashes(o.destination + "/data"), want);

        // "ask" with "no to all": nothing new is written, the message that there is nothing left to do is not an error
        o.destination = dir + "/asknone";
        prepare(o.destination);
        for (const Entry &e : oa.info.entries)
            if (!e.isDir)
                writeFile(o.destination + "/" + QString::fromStdString(e.path), QByteArray("old"));
        auto step3 = std::make_shared<std::function<void()>>();
        *step3 = [step3]() {
            QWidget *m = QApplication::activeModalWidget();
            if (m && qobject_cast<OverwriteDialog *>(m)) {
                buttonWithText(m, QStringLiteral("No to all"))->click();
                later(*step3, 100);
                return;
            }
            if (m && qobject_cast<QMessageBox *>(m)) {
                m->close();
                return;
            }
            later(*step3, 50);
        };
        later(*step3);
        Ops::extract(nullptr, oa, o, true);
        const auto left = hashes(o.destination);
        QVERIFY(!left.isEmpty());
        for (auto it = left.cbegin(); it != left.cend(); ++it)
            QVERIFY(content(o.destination + "/" + it.key()) == QByteArray("old"));
    }

    void extractSelection()
    {
        const QString dir = fresh("sel");
        const QString arch = dir + "/s.kgb";
        QCOMPARE(guiCreate(arch, 9, 3, false, QString()), 0);
        Ops::OpenedArchive oa;
        QCOMPARE(Ops::open(nullptr, arch, oa, QString(), false), Ops::Opened);
        ExtractOptions o;
        o.destination = dir + "/part";
        o.overwrite = ExtractOptions::All;
        o.selection = QStringList{QStringLiteral("data/docs")};
        QCOMPARE(Ops::extract(nullptr, oa, o, true), 0);
        auto h = hashes(o.destination);
        QVERIFY(h.contains(QStringLiteral("data/docs/manual.txt")));
        QVERIFY(h.contains(QStringLiteral("data/docs/notes/todo.md")));
        QVERIFY(!h.contains(QStringLiteral("data/readme.txt")));
    }

    void damagedArchive()
    {
        const QString dir = fresh("bad");
        const QString arch = dir + "/d.kgb";
        QCOMPARE(guiCreate(arch, 9, 3, false, QString()), 0);
        QFile f(arch);
        QVERIFY(f.open(QIODevice::ReadWrite));
        f.seek(f.size() / 2);
        char c = 0;
        f.read(&c, 1);
        f.seek(f.size() / 2);
        c ^= 0x55;
        f.write(&c, 1);
        f.close();
        JobSpec s;
        s.kind = JobSpec::Test;
        s.archive = arch.toStdString();
        Job j(s);
        QVERIFY(j.start());
        j.wait();
        QVERIFY(j.progress().result != 0);
        // the CLI agrees
        Cli t = runCli({QStringLiteral("-v"), arch}, dir);
        QVERIFY(t.rc != 0);
    }

    void noStrayWindows() { QCOMPARE(m_strays, 0); }

    void cleanupTestCase() {}
};

QTEST_MAIN(TstGui)
#include "tst_gui.moc"
