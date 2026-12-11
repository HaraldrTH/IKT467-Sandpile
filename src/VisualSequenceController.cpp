#include "VisualSequenceController.hpp"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QThread>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>
#include <QStringList>
#include <set>
#include <algorithm>
#include <stdexcept>

namespace {
struct Parsed {std::vector<int> values;QString error;};
Parsed parseRange(const QString& value,int low,int high){
    Parsed p;
    const auto items=value.split(',',Qt::KeepEmptyParts);
    if(value.trimmed().isEmpty()||items.size()>10000){p.error="Empty or oversized range";return p;}
    for(const auto& item:items){
        const auto parts=item.trimmed().split(':');
        if(parts.size()!=1&&parts.size()!=3){p.error="Expected value or start:end:step";return p;}
        bool aok=false,bok=false,cok=false;
        const int a=parts[0].toInt(&aok);
        const int b=parts.size()==1?a:parts[1].toInt(&bok);
        const int step=parts.size()==1?1:parts[2].toInt(&cok);
        if(parts.size()==1){bok=true;cok=true;}
        if(!aok||!bok||!cok||a<low||b>high||b<a||step<=0||(b-a)/step>9999){p.error="Invalid range: "+item;return p;}
        for(int v=a;v<=b;v+=step)p.values.push_back(v);
        if(p.values.size()>10000){p.error="Too many values";return p;}
    }
    std::set<int> unique(p.values.begin(),p.values.end());p.values.assign(unique.begin(),unique.end());return p;
}
QString get(const QVariantMap& m,const char* key){return m.value(QLatin1String(key)).toString().trimmed();}
qulonglong count(const QVariantMap& m,const char* key,bool& ok){return get(m,key).toULongLong(&ok);}
QString numbered(const char* prefix,qulonglong i){return QString("%1_%2").arg(prefix).arg(i,4,10,QChar('0'));}
}
VisualSequenceController::VisualSequenceController(VisualController* visual,QObject* parent):QObject(parent),visual_(visual){
    timer_.setInterval(100);
    connect(&timer_,&QTimer::timeout,this,&VisualSequenceController::tick);
    connect(visual_,&VisualController::initializationFinished,this,[this](const QString& error){
        if(!initPending_)return;
        initPending_=false;
        if(!running_)return;
        if(!error.isEmpty()){finishSequence("Initialization failed: "+error);return;}
        trialFreq_={};trialReady_=true;additionIndex_=0;inAvalanche_=false;
        status_=QString("Configuration %1/%2, trial %3/%4").arg(jobIndex_+1).arg(static_cast<qulonglong>(jobs_.size())).arg(trialIndex_+1).arg(trials_);
        emit changed();
    });
    connect(visual_,&VisualController::advanceFinished,this,[this]{
        if(running_&&trialReady_&&inAvalanche_&&!visual_->busy()&&!visual_->active()){
            try{finishAddition();}catch(const std::exception& e){finishSequence("Error: "+QString::fromUtf8(e.what()));}
        }
    });
}
QString VisualSequenceController::validate(const QVariantMap& config)const{
    const auto names=get(config,"geometries").split(',',Qt::SkipEmptyParts);
    if(names.empty())return "Choose at least one 2D geometry";
    int degree=0;
    for(const auto& raw:names){const auto n=raw.trimmed();
        if(n=="square4")degree=std::max(degree,4);
        else if(n=="square8")degree=std::max(degree,8);
        else if(n=="triangular6")degree=std::max(degree,6);
        else return "Visual sequence supports only square4, square8 and triangular6";
    }
    const auto sizes=parseRange(get(config,"sizes"),3,200);
    if(!sizes.error.isEmpty())return "Side lengths: "+sizes.error;
    const bool relative=get(config,"thresholdMode")=="relative";
    if(get(config,"thresholdMode")!="absolute" && !relative && !get(config,"thresholdMode").isEmpty())return "Threshold mode must be absolute or relative";
    const auto thresholds=parseRange(get(config,"thresholds"),relative?1:degree+1,1000000000);
    if(!thresholds.error.isEmpty())return "Thresholds must exceed every selected geometry's neighbor count: "+thresholds.error;
    bool ok=false;const auto trials=count(config,"trials",ok);if(!ok||!trials)return "Invalid independent trial count";
    const auto adds=count(config,"additions",ok);if(!ok||!adds)return "Invalid stress additions per trial";
    const auto save=count(config,"saveEvery",ok);if(!ok||!save)return "Invalid save interval";
    count(config,"seed",ok);if(!ok)return "Seed must be an unsigned 64-bit integer";
    const auto min=count(config,"excessMin",ok);if(!ok||min<1||min>1000000)return "Invalid minimum initial excess";
    const auto max=count(config,"excessMax",ok);if(!ok||max<min||max>1000000)return "Invalid maximum initial excess";
    for(int th:thresholds.values)if(static_cast<qulonglong>(th)+(relative?degree:0)+max>1000000000ULL)return "Threshold plus initial excess exceeds 1 billion";
    const auto jobCount=static_cast<qulonglong>(names.size())*sizes.values.size()*thresholds.values.size();
    if(jobCount>50000000ULL/trials/adds)return "Visual sweep exceeds 50 million additions";
    if(get(config,"outputRoot").isEmpty())return "Output directory cannot be empty";
    return {};
}
QString VisualSequenceController::start(const QVariantMap& config,int stepsPerSecond){
    if(running_)return "Stop the current visual sequence first";
    const auto error=validate(config);if(!error.isEmpty())return error;
    jobs_.clear();
    const auto sizes=parseRange(get(config,"sizes"),3,200).values;
    const auto thresholds=parseRange(get(config,"thresholds"),1,1000000000).values;
    for(const auto& name:get(config,"geometries").split(',',Qt::SkipEmptyParts))
        for(int size:sizes)for(int threshold:thresholds){
            const auto kind=sandpile::parse_geometry(name.trimmed().toStdString());
            const int effective=threshold+(get(config,"thresholdMode")=="relative"?sandpile::Geometry(kind).degree():0);
            jobs_.push_back({name.trimmed(),size,effective});
        }
    std::set<QString> distinct;
    std::vector<Job> unique;
    for(const auto& j:jobs_){auto k=j.name+"/"+QString::number(j.side)+"/"+QString::number(j.threshold);if(distinct.insert(k).second)unique.push_back(j);}
    jobs_.swap(unique);
    bool ok=false;
    trials_=count(config,"trials",ok);additions_=count(config,"additions",ok);
    saveEvery_=count(config,"saveEvery",ok);baseSeed_=count(config,"seed",ok);
    excessMin_=static_cast<int>(count(config,"excessMin",ok));excessMax_=static_cast<int>(count(config,"excessMax",ok));
    QDir root(QDir::current().absoluteFilePath(get(config,"outputRoot")));
    if(!root.exists()&&!QDir().mkpath(root.absolutePath()))return "Cannot create output directory";
    outputPath_=root.filePath("visual_"+QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz")+"_"+QUuid::createUuid().toString(QUuid::WithoutBraces).left(6));
    if(!QDir().mkpath(outputPath_))return "Cannot create visual batch directory";
    jobIndex_=0;trialIndex_=0;additionIndex_=0;completed_=0;
    total_=static_cast<qulonglong>(jobs_.size())*trials_*additions_;
    trialFreq_={};combinedFreq_={};running_=true;paused_=false;trialReady_=false;inAvalanche_=false;initPending_=false;
    setSpeed(stepsPerSecond);timer_.start();status_="Starting visual sequence";emit changed();return {};
}
void VisualSequenceController::setSpeed(int stepsPerSecond){timer_.setInterval(1000/std::max(1,std::min(60,stepsPerSecond)));}
void VisualSequenceController::pauseResume(){if(!running_)return;paused_=!paused_;if(paused_)timer_.stop();else timer_.start();status_=paused_?"Paused":"Running";emit changed();}
void VisualSequenceController::stepOnce(){if(running_&&paused_)tick();}
QString VisualSequenceController::configFolder()const{return outputPath_+"/"+numbered("configuration",jobIndex_+1);}
QString VisualSequenceController::trialFolder()const{return configFolder()+"/"+numbered("trial",trialIndex_+1);}
void VisualSequenceController::writeCheckpoint(const QString& folder,const QString& state){
    sandpile::fs::path target=folder.toStdString();
    if(sandpile::fs::exists(target))throw std::runtime_error("Output already exists: "+target.string());
    const sandpile::fs::path temp=target.string()+".tmp";
    if(sandpile::fs::exists(temp))throw std::runtime_error("Temporary results already exist: "+temp.string());
    sandpile::fs::create_directories(temp);
    trialFreq_.export_to(temp);
    const auto& job=jobs_.at(jobIndex_);
    QJsonObject obj{{"geometry",job.name},{"side_length",job.side},{"dimensions",2},{"threshold",job.threshold},
        {"trial_seed",QString::number(trialSeed_)},{"base_seed",QString::number(baseSeed_)},
        {"trial_number",static_cast<qint64>(trialIndex_+1)},
        {"completed_additions",static_cast<qint64>(trialFreq_.recorded)},
        {"planned_additions",static_cast<qint64>(additions_)},
        {"initial_excess_min",excessMin_},{"initial_excess_max",excessMax_},
        {"status",state},{"distance_encoding","distance_squared_x4"}};
    QFile file(QString::fromStdString((temp/"parameters.json").string()));
    if(!file.open(QIODevice::WriteOnly))throw std::runtime_error("Cannot write visual metadata");
    file.write(QJsonDocument(obj).toJson());file.close();
    // Keep the temporary directory intact on failure. Retry Windows sharing violations.
    for(int attempt=0;attempt<12;++attempt){
        std::error_code ec;sandpile::fs::rename(temp,target,ec);
        if(!ec)return;
        if(ec!=std::errc::permission_denied
#ifdef _WIN32
           && ec.value()!=32 && ec.value()!=33
#endif
        )throw std::runtime_error("Unable to finalize visual output: "+ec.message()+" at "+temp.string());
        QThread::msleep(static_cast<unsigned long>(50*(attempt+1)));
    }
    throw std::runtime_error("Rename denied; results retained at "+temp.string());
}
void VisualSequenceController::beginTrial(){
    const auto& job=jobs_.at(jobIndex_);
    trialSeed_=sandpile::splitmix64(baseSeed_+static_cast<qulonglong>(jobIndex_)*trials_+trialIndex_);
    const auto error=visual_->initialize(job.name,job.side,job.threshold,excessMin_,excessMax_,QString::number(trialSeed_));
    if(!error.isEmpty())throw std::runtime_error(error.toStdString());
    initPending_=true;status_="Initializing trial in background...";emit changed();
}
void VisualSequenceController::finishAddition(){
    trialFreq_.record(visual_->outcome());++additionIndex_;++completed_;inAvalanche_=false;
    if(additionIndex_%saveEvery_==0&&additionIndex_<additions_)
        writeCheckpoint(trialFolder()+"/"+numbered("snapshot",additionIndex_),"partial");
    emit changed();
}
void VisualSequenceController::finishTrial(const QString& state){
    if(trialReady_){writeCheckpoint(trialFolder()+"/final",state);combinedFreq_.merge(trialFreq_);trialReady_=false;}
    ++trialIndex_;
    if(trialIndex_>=trials_){
        combinedFreq_.export_to(sandpile::fs::path((configFolder()+"/combined_frequency").toStdString()));
        ++jobIndex_;trialIndex_=0;combinedFreq_={};
    }
    emit changed();
}
void VisualSequenceController::finishSequence(const QString& state){
    timer_.stop();running_=false;paused_=false;status_=state+" — output: "+outputPath_;emit changed();
}
void VisualSequenceController::stop(){
    if(!running_)return;
    timer_.stop();
    try{
        // Cancellation never records an unfinished avalanche. The most recent
        // completed additions are preserved, and unfinished work is discarded.
        if(initPending_||visual_->busy())visual_->cancelCurrentOperation();
        initPending_=false;
        if(trialReady_&&inAvalanche_)inAvalanche_=false;
        if(trialReady_)finishTrial("interrupted");
        if(jobIndex_<jobs_.size()&&combinedFreq_.recorded)
            combinedFreq_.export_to(sandpile::fs::path((configFolder()+"/combined_frequency").toStdString()));
        finishSequence("Interrupted; completed observations saved");
    }catch(const std::exception& e){finishSequence("Save failed: "+QString::fromUtf8(e.what()));}
}
void VisualSequenceController::tick(){
    if(!running_)return;
    try{
        if(jobIndex_>=jobs_.size()){finishSequence("Complete");return;}
        if(initPending_||visual_->busy())return;
        if(!trialReady_){beginTrial();return;}
        if(inAvalanche_){visual_->advance();return;}
        if(additionIndex_>=additions_){finishTrial("complete");return;}
        const auto error=visual_->addRandomStress();if(!error.isEmpty())throw std::runtime_error(error.toStdString());
        inAvalanche_=visual_->active();if(!inAvalanche_)finishAddition();
    }catch(const std::exception& e){finishSequence("Error: "+QString::fromUtf8(e.what()));}
}
