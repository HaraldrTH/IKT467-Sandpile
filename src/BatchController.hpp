#pragma once
#include <QObject>
#include <QProcess>
#include <QVariantMap>
#include <QString>

class BatchController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(bool cancelPending READ cancelPending NOTIFY changed)
    Q_PROPERTY(qint64 overallCompleted READ overallCompleted NOTIFY changed)
    Q_PROPERTY(qint64 overallTotal READ overallTotal NOTIFY changed)
    Q_PROPERTY(qint64 currentCompleted READ currentCompleted NOTIFY changed)
    Q_PROPERTY(qint64 currentTotal READ currentTotal NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString logText READ logText NOTIFY changed)
    Q_PROPERTY(QString outputPath READ outputPath NOTIFY changed)
    Q_PROPERTY(QVariantMap analytics READ analytics NOTIFY analyticsChanged)
public:
    explicit BatchController(QObject *parent=nullptr);
    bool running() const { return process_.state()!=QProcess::NotRunning; }
    bool cancelPending() const { return cancelPending_; }
    qint64 overallCompleted() const { return overallCompleted_; }
    qint64 overallTotal() const { return overallTotal_; }
    qint64 currentCompleted() const { return currentCompleted_; }
    qint64 currentTotal() const { return currentTotal_; }
    QString status() const { return status_; }
    QString logText() const { return logText_; }
    QString outputPath() const { return outputPath_; }
    QVariantMap analytics() const { return analytics_; }
    Q_INVOKABLE QString validate(const QVariantMap &config) const;
    Q_INVOKABLE bool startBatch(const QVariantMap &config);
    Q_INVOKABLE QString saveConfiguration(const QVariantMap &config,const QString& path) const;
    Q_INVOKABLE QVariantMap loadConfiguration(const QString& path) const;
    Q_INVOKABLE void stopBatch();
    Q_INVOKABLE QVariantList loadReferenceCsv(const QString& path) const;
signals:
    void changed();
    void analyticsChanged();
private:
    QProcess process_;
    QByteArray buffer_;
    QVariantMap analytics_;
    bool cancelPending_=false;
    qint64 overallCompleted_=0,overallTotal_=0,currentCompleted_=0,currentTotal_=0;
    QString status_="Ready",logText_,outputPath_,stopFile_;
    void consumeOutput(const QByteArray &bytes);
    void acceptLine(const QString &line);
    void appendLog(const QString &line);
    void cleanupFlag();
};
