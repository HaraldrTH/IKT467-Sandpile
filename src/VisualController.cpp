#include "VisualController.hpp"
#include <QVariant>
#include <limits>
#include <stdexcept>

VisualController::VisualController(QObject* parent):QObject(parent){
    connect(&initWatcher_,&QFutureWatcher<std::shared_ptr<InitResult>>::finished,this,[this]{
        const auto result=initWatcher_.result();initializing_=false;
        if(!result->error.isEmpty()){
            status_="Initialization failed: "+result->error;publish();emit initializationFinished(result->error);return;
        }
        lattice_=std::move(result->lattice);rng_=result->rng;
        side_=pendingSide_;threshold_=pendingThreshold_;geometry_=pendingGeometry_;
        outcome_={};originRow_=originCol_=-1;visited_.clear();active_=false;
        status_="Stable randomized lattice ready. Add stress to begin an avalanche.";
        publish();emit initializationFinished({});
    });
    connect(&stepWatcher_,&QFutureWatcher<std::shared_ptr<StepResult>>::finished,this,[this]{
        auto result=stepWatcher_.result();stepping_=false;
        if(!result->error.isEmpty()){
            status_="Step failed: "+result->error;active_=false;publish();emit advanceFinished();return;
        }
        const auto& round=result->round;
        if(round.toppled_indices.empty()){
            active_=false;status_="Stable. Avalanche complete.";publish();emit advanceFinished();return;
        }
        ++outcome_.duration;outcome_.topplings+=round.toppled_indices.size();
        outcome_.peak_simultaneous=std::max(outcome_.peak_simultaneous,static_cast<std::uint64_t>(round.toppled_indices.size()));
        outcome_.boundary_loss+=round.boundary_loss;
        for(auto idx:round.toppled_indices)if(visited_.insert(idx).second){
            ++outcome_.toppled_cells;
            const int row=static_cast<int>(idx/side_),col=static_cast<int>(idx%side_);
            outcome_.distance_squared_x4=std::max(outcome_.distance_squared_x4,
                lattice_->geometry().distance_squared_x4(originRow_,originCol_,row,col));
        }
        active_=!lattice_->stable();
        status_=active_?QString("Round %1: %2 simultaneous topplings; more remain.").arg(outcome_.duration).arg(static_cast<qulonglong>(round.toppled_indices.size()))
                       :QString("Avalanche complete after %1 synchronous rounds.").arg(outcome_.duration);
        publish();emit advanceFinished();
    });
}
void VisualController::publish(){
    cells_.clear();
    if(lattice_){cells_.reserve(static_cast<qsizetype>(lattice_->cells().size()));
        for(const auto stress:lattice_->cells())cells_.append(QVariant::fromValue(static_cast<qlonglong>(stress)));}
    emit changed();
}
QString VisualController::initialize(const QString& geometry,int side,int threshold,int minExcess,int maxExcess,const QString& seed){
    if(busy())return "A visualization calculation is already running";
    if(active_)return "Finish the current avalanche before reinitializing";
    try{
        if(side<3||side>200)return "Visual mode requires side length 3..200";
        if(minExcess<1||maxExcess<minExcess||maxExcess>1000000)return "Invalid initial excess range";
        bool ok=false;auto parsedSeed=seed.toULongLong(&ok);if(!ok)return "Seed must be unsigned integer";
        const auto kind=sandpile::parse_geometry(geometry.toStdString());
        if(sandpile::Geometry(kind).is3d())return "Visual mode supports only 2D geometries";
        if(threshold<=sandpile::Geometry(kind).degree()||threshold>1000000000-maxExcess)return "Invalid threshold";
        // Do not touch a lattice while a worker owns it. All updates are
        // published on this controller's GUI thread after the future completes.
        lattice_.reset();side_=0;cells_.clear();outcome_={};active_=false;
        pendingSide_=side;pendingThreshold_=threshold;pendingGeometry_=geometry;
        cancelToken_=std::make_shared<std::atomic<bool>>(false);
        const auto cancel=cancelToken_;
        initializing_=true;status_="Initializing and stabilizing lattice in background...";publish();
        initWatcher_.setFuture(QtConcurrent::run([kind,side,threshold,minExcess,maxExcess,parsedSeed,cancel]{
            auto result=std::make_shared<InitResult>();
            try{
                auto next=std::make_unique<sandpile::Lattice>(side,threshold,kind);
                std::mt19937_64 rng(parsedSeed);
                std::uniform_int_distribution<sandpile::Stress> init(threshold+minExcess,threshold+maxExcess);
                for(int r=0;r<side;++r)for(int c=0;c<side;++c){
                    if(cancel->load())throw sandpile::Cancelled();
                    next->set(r,c,init(rng));
                }
                next->settle(-1,-1,[cancel]{return cancel->load();});
                result->lattice=std::move(next);result->rng=rng;
            }catch(const std::exception& e){result->error=QString::fromUtf8(e.what());}
            return result;
        }));
        return {};
    }catch(const std::exception& e){return QString::fromUtf8(e.what());}
}
QString VisualController::addRandomStress(){
    if(busy())return "Simulation is busy";
    if(!lattice_)return "Initialize a lattice first";
    if(active_)return "Finish the current avalanche first";
    try{
        std::uniform_int_distribution<int> pick(0,side_-1);
        originRow_=pick(rng_);originCol_=pick(rng_);
        lattice_->add_stress(originRow_,originCol_);
        outcome_={};visited_.clear();active_=!lattice_->stable();
        status_=active_?QString("Stress added at row %1, col %2. Advance synchronous rounds.").arg(originRow_).arg(originCol_)
                      :QString("Stress added at row %1, col %2. No avalanche.").arg(originRow_).arg(originCol_);
        publish();return {};
    }catch(const std::exception& e){return QString::fromUtf8(e.what());}
}
bool VisualController::advance(){
    if(stepping_)return true;
    if(initializing_||!lattice_||!active_)return false;
    stepping_=true;cancelToken_=std::make_shared<std::atomic<bool>>(false);
    const auto cancel=cancelToken_;auto lattice=lattice_.get();
    stepWatcher_.setFuture(QtConcurrent::run([cancel,lattice]{
        auto result=std::make_shared<StepResult>();
        try{result->round=lattice->topple_round([cancel]{return cancel->load();});}
        catch(const std::exception& e){result->error=QString::fromUtf8(e.what());}
        return result;
    }));
    emit changed();return true;
}
void VisualController::cancelCurrentOperation(){if(cancelToken_)cancelToken_->store(true);}
void VisualController::stop(){if(!lattice_||!active_)return;
    status_="Playback paused. Resume with Step or Play.";emit changed();}
