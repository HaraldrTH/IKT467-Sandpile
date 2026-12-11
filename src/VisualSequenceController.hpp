#pragma once
#include "VisualController.hpp"
#include "experiment.hpp"
#include <QObject>
#include <QTimer>
#include <QVariantMap>
#include <QString>
#include <vector>
#include <memory>

class VisualSequenceController final: public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(bool paused READ paused NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString outputPath READ outputPath NOTIFY changed)
    Q_PROPERTY(qulonglong completed READ completed NOTIFY changed)
    Q_PROPERTY(qulonglong total READ total NOTIFY changed)
    Q_PROPERTY(qulonglong trialCompleted READ trialCompleted NOTIFY changed)
    Q_PROPERTY(qulonglong trialTotal READ trialTotal NOTIFY changed)
public:
    explicit VisualSequenceController(VisualController* visual,QObject* parent=nullptr);
    bool running()const{return running_;}
    bool paused()const{return paused_;}
    QString status()const{return status_;}
    QString outputPath()const{return outputPath_;}
    qulonglong completed()const{return completed_;}
    qulonglong total()const{return total_;}
    qulonglong trialCompleted()const{return additionIndex_;}
    qulonglong trialTotal()const{return additions_;}
    Q_INVOKABLE QString validate(const QVariantMap& config) const;
    Q_INVOKABLE QString start(const QVariantMap& config,int stepsPerSecond);
    Q_INVOKABLE void pauseResume();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void setSpeed(int stepsPerSecond);
    Q_INVOKABLE void stepOnce();
signals:
    void changed();
private:
    struct Job {QString name;int side;int threshold;};
    VisualController* visual_;
    QTimer timer_;
    std::vector<Job> jobs_;
    std::size_t jobIndex_=0;
    qulonglong trialIndex_=0,additionIndex_=0,completed_=0,total_=0;
    qulonglong trials_=0,additions_=0,saveEvery_=0,baseSeed_=0,trialSeed_=0;
    int excessMin_=1,excessMax_=3;
    bool running_=false,paused_=false,inAvalanche_=false,trialReady_=false,initPending_=false;
    QString status_="Ready",outputPath_;
    sandpile::Frequencies trialFreq_,combinedFreq_;
    void tick();
    void beginTrial();
    void finishAddition();
    void finishTrial(const QString& state);
    void writeCheckpoint(const QString& folder,const QString& state);
    void finishSequence(const QString& state);
    QString configFolder()const;
    QString trialFolder()const;
};
