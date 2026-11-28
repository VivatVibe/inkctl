#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVector>
#include <atomic>
#include <memory>

#include "cupsrunner.h"

struct PrinterInfo {
    QString name;
    QString state; // "idle", "printing", "error", "unknown"
    QString statusText;
};

struct PrintJob {
    QString jobId;
    QString printer;
    QString user;
    qint64 sizeBytes = 0;
    QString submitted;
};

struct PrintOption {
    QString key;
    QString displayName;
    QString currentValue;
    QString pendingValue;
    QStringList choices;
};

struct ActionResult {
    bool ok = false;
    QString jobId;
    QString error;
};

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList printers READ printers NOTIFY stateChanged)
    Q_PROPERTY(QString selectedPrinter READ selectedPrinter NOTIFY stateChanged)
    Q_PROPERTY(QString defaultPrinter READ defaultPrinter NOTIFY stateChanged)
    Q_PROPERTY(QString printerState READ printerState NOTIFY stateChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY stateChanged)
    Q_PROPERTY(QVariantList jobs READ jobs NOTIFY stateChanged)
    Q_PROPERTY(int jobCount READ jobCount NOTIFY stateChanged)
    Q_PROPERTY(QVariantList options READ options NOTIFY optionsChanged)
    Q_PROPERTY(bool hasUnsavedOptions READ hasUnsavedOptions NOTIFY optionsChanged)
    Q_PROPERTY(QString webUrl READ webUrl NOTIFY stateChanged)
    Q_PROPERTY(QString cupsUrl READ cupsUrl NOTIFY stateChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString noticeKind READ noticeKind NOTIFY noticeChanged)
    Q_PROPERTY(QString noticeType READ noticeType NOTIFY noticeChanged)
    Q_PROPERTY(QString noticeDetail READ noticeDetail NOTIFY noticeChanged)

public:
    static constexpr const char *kPreferredPrinter = "Epson_L385";
    static constexpr const char *kFallbackWebUrl = "http://EPSON8B5011.local/";
    static constexpr const char *kDefaultTestPage = "/usr/share/cups/data/testprint";

    explicit Backend(std::shared_ptr<CommandRunner> runner = nullptr,
                     bool asyncMode = true,
                     const QString &testPagePath = QString::fromLatin1(kDefaultTestPage),
                     QObject *parent = nullptr);
    ~Backend() override;

    QStringList printers() const;
    QString selectedPrinter() const { return m_selectedPrinter; }
    QString defaultPrinter() const { return m_defaultPrinter; }
    QString printerState() const { return m_printerState; }
    QString statusText() const { return m_statusText; }
    QVariantList jobs() const;
    int jobCount() const { return m_jobs.size(); }
    QVariantList options() const;
    bool hasUnsavedOptions() const;
    QString webUrl() const { return m_webUrl; }
    QString cupsUrl() const;
    bool busy() const { return m_busy; }
    QString noticeKind() const { return m_noticeKind; }
    QString noticeType() const { return m_noticeType; }
    QString noticeDetail() const { return m_noticeDetail; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void selectPrinter(const QString &name);
    Q_INVOKABLE void runNozzleCheck();
    Q_INVOKABLE void runHeadClean();
    Q_INVOKABLE void printTestPage();
    Q_INVOKABLE void cancelJob(const QString &jobId);
    Q_INVOKABLE void setOptionValue(const QString &key, const QString &value);
    Q_INVOKABLE void resetPendingOptions();
    Q_INVOKABLE void saveOptions();
    Q_INVOKABLE void openWebConfig();
    Q_INVOKABLE void openCupsAdmin();
    Q_INVOKABLE void clearNotice();

    // Synchronous entry points used by CLI mode and unit tests.
    bool refreshSync(const QString &preferredPrinter = {});
    ActionResult runNozzleCheckSync(const QString &printer = {});
    ActionResult runHeadCleanSync(const QString &printer = {});
    ActionResult printTestPageSync(const QString &printer = {});
    ActionResult cancelJobSync(const QString &jobId);
    ActionResult saveOptionsSync();
    QJsonObject statusJson() const;

    // Pure parsers covered directly by unit tests.
    static void parseLpstatPrinters(const QString &output,
                                    QVector<PrinterInfo> &printers,
                                    QString &defaultPrinter);
    static QVector<PrintJob> parseLpstatJobs(const QString &output);
    static QVector<PrintOption> parseLpoptions(const QString &output);
    static QString parseAvahiWebUrl(const QString &output, const QString &printerName);
    static QString parseLpJobId(const QString &output);

signals:
    void stateChanged();
    void optionsChanged();
    void busyChanged();
    void noticeChanged();

private:
    struct RefreshSnapshot {
        QVector<PrinterInfo> printers;
        QString defaultPrinter;
        QString selectedPrinter;
        QVector<PrintJob> allJobs;
        QVector<PrintOption> options;
        QString webUrl;
        QString error;
        bool ok = false;
    };

    static RefreshSnapshot fetchSnapshot(const std::shared_ptr<CommandRunner> &runner,
                                         const QString &currentSelection);
    void applySnapshot(const RefreshSnapshot &snapshot);
    void setBusy(bool value);
    void setNotice(const QString &kind, const QString &type, const QString &detail = {});
    QString resolveTargetPrinter(const QString &overridePrinter) const;

    std::shared_ptr<CommandRunner> m_runner;
    bool m_asyncMode = true;
    QString m_testPagePath;
    std::shared_ptr<std::atomic<bool>> m_alive;

    QVector<PrinterInfo> m_printers;
    QString m_defaultPrinter;
    QString m_selectedPrinter;
    QString m_printerState = "unknown";
    QString m_statusText;
    QVector<PrintJob> m_jobs;
    QVector<PrintOption> m_options;
    QString m_webUrl = QString::fromLatin1(kFallbackWebUrl);
    bool m_busy = false;
    QString m_noticeKind;
    QString m_noticeType;
    QString m_noticeDetail;
};
