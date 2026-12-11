#pragma once
#include "sandpile.hpp"
#include <QObject>
#include <QFutureWatcher>
#include <QtConcurrent>
#include <atomic>
#include <QVariantList>
#include <QString>
#include <memory>
#include <random>
#include <unordered_set>

class VisualController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList cells READ cells NOTIFY changed)
    Q_PROPERTY(int side READ side NOTIFY changed)
    Q_PROPERTY(int threshold READ threshold NOTIFY changed)
    Q_PROPERTY(QString geometry READ geometry NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(qulonglong duration READ duration NOTIFY changed)
    Q_PROPERTY(qulonglong topplings READ topplings NOTIFY changed)
    Q_PROPERTY(qulonglong toppledCells READ toppledCells NOTIFY changed)
    Q_PROPERTY(qulonglong boundaryLoss READ boundaryLoss NOTIFY changed)
    Q_PROPERTY(qulonglong peakSimultaneous READ peakSimultaneous NOTIFY changed)
    Q_PROPERTY(qulonglong distanceSquaredX4 READ distanceSquaredX4 NOTIFY changed)
public:
    explicit VisualController(QObject *parent=nullptr);
    ~VisualController() override {cancelCurrentOperation();initWatcher_.waitForFinished();stepWatcher_.waitForFinished();}
    const sandpile::Outcome& outcome() const {return outcome_;}
    QVariantList cells() const { return cells_; }
    int side() const { return side_; }
    int threshold() const {return threshold_;}
    QString geometry() const {return geometry_;}
    QString status() const {return status_;}
    bool active() const {return active_;}
    bool busy() const {return initializing_||stepping_;}
    qulonglong duration() const {return outcome_.duration;}
    qulonglong topplings() const {return outcome_.topplings;}
    qulonglong toppledCells() const {return outcome_.toppled_cells;}
    qulonglong boundaryLoss() const {return outcome_.boundary_loss;}
    qulonglong peakSimultaneous() const {return outcome_.peak_simultaneous;}
    qulonglong distanceSquaredX4() const {return outcome_.distance_squared_x4;}
    Q_INVOKABLE QString initialize(const QString& geometry,int side,int threshold,int minExcess,int maxExcess,const QString& seed);
    Q_INVOKABLE QString addRandomStress();
    Q_INVOKABLE bool advance();
    Q_INVOKABLE void stop();
    void cancelCurrentOperation();
signals:
    void changed();
    void initializationFinished(QString error);
    void advanceFinished();
private:
    std::unique_ptr<sandpile::Lattice> lattice_;
    std::mt19937_64 rng_;
    QVariantList cells_;
    QString status_="Choose a configuration and initialize a lattice.";
    QString geometry_="square4";
    int side_=0,threshold_=0,originRow_=-1,originCol_=-1;
    bool active_=false,initializing_=false,stepping_=false;
    struct InitResult {std::unique_ptr<sandpile::Lattice> lattice;std::mt19937_64 rng;QString error;};
    struct StepResult {sandpile::RoundResult round;QString error;};
    QFutureWatcher<std::shared_ptr<InitResult>> initWatcher_;
    QFutureWatcher<std::shared_ptr<StepResult>> stepWatcher_;
    std::shared_ptr<std::atomic<bool>> cancelToken_;
    int pendingSide_=0,pendingThreshold_=0;
    QString pendingGeometry_;
    sandpile::Outcome outcome_;
    std::unordered_set<std::size_t> visited_;
    void publish();
};
