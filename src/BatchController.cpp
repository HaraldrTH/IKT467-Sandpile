#include "BatchController.hpp"
#include <QCoreApplication>
#include <QDateTime>
#include <QHash>
#include <QtGlobal>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringList>
#include <QUuid>
#include <QTextStream>
#include <QJsonDocument>
#include <QJsonObject>
#include <limits>

namespace {
struct ParsedValues { QList<qint64> values; QString error; };
ParsedValues parseValues(const QString &text,bool allowRange,qint64 minimum,qint64 maximum) {
    ParsedValues p;
    const auto s=text.trimmed();
    const QStringList chunks=s.split(',',Qt::KeepEmptyParts);
    if(s.isEmpty()||chunks.size()>10000) {p.error="Parameter list is empty or too large";return p;}
    for(const auto &chunk:chunks) {
        if(chunk.contains(':') && allowRange) {
            const auto parts=chunk.split(':');
            if(parts.size()!=3){p.error="Use start:end:step for ranges";return p;}
            bool ok1=false,ok2=false,ok3=false;
            auto lo=parts[0].toLongLong(&ok1),hi=parts[1].toLongLong(&ok2),step=parts[2].toLongLong(&ok3);
            if(!ok1||!ok2||!ok3||step<=0||lo<minimum||hi>maximum||hi<lo){p.error="Invalid range: "+chunk;return p;}
            if((hi-lo)/step>9999){p.error="Too many values in a range";return p;}
            for(auto i=lo;i<=hi;i+=step) p.values.append(i);
        } else {
            bool ok=false;auto v=chunk.trimmed().toLongLong(&ok);
            if(!ok||v<minimum||v>maximum){p.error="Invalid parameter: "+chunk;return p;}
            p.values.append(v);
        }
    }
    return p;
}
qint64 num(const QVariantMap &m,const char *key,qint64 fallback) {
    bool ok=false;auto value=m.value(QLatin1String(key),fallback).toString().toLongLong(&ok);
    return ok?value:-1;
}
QString str(const QVariantMap &m,const char *key,const QString &fallback={}) {
    return m.value(QLatin1String(key),fallback).toString().trimmed();
}
QStringList chosenGeometries(const QVariantMap &m) {
    QStringList values;
    for(const auto &s:str(m,"geometries").split(',',Qt::SkipEmptyParts)) values<<s.trimmed();
    values.removeDuplicates();return values;
}
}

BatchController::BatchController(QObject *parent):QObject(parent) {
    process_.setProcessChannelMode(QProcess::SeparateChannels);
    connect(&process_,&QProcess::readyReadStandardError,this,[this]{consumeOutput(process_.readAllStandardError());});
    connect(&process_,&QProcess::readyReadStandardOutput,this,[this]{consumeOutput(process_.readAllStandardOutput());});
    connect(&process_,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e){
        if(e==QProcess::FailedToStart) {status_="Unable to start batch executable: "+process_.errorString();appendLog(status_);cleanupFlag();emit changed();}
    });
    connect(&process_,QOverload<int,QProcess::ExitStatus>::of(&QProcess::finished),this,[this](int code,QProcess::ExitStatus exitStatus){
        consumeOutput(process_.readAllStandardError());consumeOutput(process_.readAllStandardOutput());
        if(!buffer_.isEmpty()) {acceptLine(QString::fromUtf8(buffer_));buffer_.clear();}
        if(exitStatus!=QProcess::NormalExit)status_="Process crashed";
        else if(code==0)status_="Complete — results saved";
        else if(code==2)status_="Stopped — partial results saved";
        else status_="Failed (exit code "+QString::number(code)+") — see log";
        cancelPending_=false;cleanupFlag();emit changed();
    });
}
QString BatchController::validate(const QVariantMap &cfg) const {
    const auto geos=chosenGeometries(cfg);
    if(geos.isEmpty())return "Select at least one geometry";
    int largestDegree=0;
    for(const auto &g:geos){
        if(g=="square4")largestDegree=qMax(largestDegree,4);
        else if(g=="square8")largestDegree=qMax(largestDegree,8);
        else if(g=="triangular6")largestDegree=qMax(largestDegree,6);
        else if(g=="cubic6")largestDegree=qMax(largestDegree,6);
        else if(g=="fcc12")largestDegree=qMax(largestDegree,12);
        else if(g=="cubic26")largestDegree=qMax(largestDegree,26);
        else return "Unsupported geometry: "+g;
    }
    const auto sizes=parseValues(str(cfg,"sizes"),true,3,10000);
    if(!sizes.error.isEmpty())return "Sizes: "+sizes.error;
    const auto thresholdMode=str(cfg,"thresholdMode","absolute");
    if(thresholdMode!="absolute"&&thresholdMode!="relative")return "Threshold mode must be absolute or relative";
    const auto thresholds=parseValues(str(cfg,"thresholds"),true,1,1000000000);
    if(!thresholds.error.isEmpty())return "Thresholds: "+thresholds.error;
    if(thresholdMode=="absolute")for(auto n:thresholds.values)
        if(n<=largestDegree)return "Every absolute threshold must be strictly greater than the largest selected neighbor count ("+QString::number(largestDegree)+")";
    const auto trials=num(cfg,"trials",1),adds=num(cfg,"additions",1000),save=num(cfg,"saveEvery",500),seed=num(cfg,"seed",12345);
    const auto min=num(cfg,"excessMin",1),max=num(cfg,"excessMax",3);
    if(trials<1||adds<1||save<1||seed<0||min<1||max<min||max>1000000000)return "Invalid trials, additions, seed, save interval or initialization range";
    for(auto t:thresholds.values)if(t+max+(thresholdMode=="relative"?largestDegree:0)>1000000000)return "Threshold plus initial excess exceeds supported range";
    if(str(cfg,"outputMode","compact")!="compact"&&str(cfg,"outputMode","compact")!="detailed")return "Invalid output mode";
    if(str(cfg,"algorithm","active")!="active"&&str(cfg,"algorithm","active")!="reference")return "Invalid toppling algorithm";
    const auto pTrials=num(cfg,"progressTrials",250),pMs=num(cfg,"progressMs",500);
    if(pTrials<1||pMs<1)return "Progress intervals must be positive";
    const auto analyticsMs=num(cfg,"analyticsMs",1500);
    if(analyticsMs<100||analyticsMs>3600000)return "Analytics update interval must be 100..3600000 ms";
    const auto memory=num(cfg,"maxMemoryMiB",1024);
    if(memory<1||memory>1048576)return "Invalid memory budget";
    const QStringList allowed={"duration","distance","topplings","toppled_cells","peak_topples"};
    const auto selected=str(cfg,"metrics","all");
    if(selected!="all"){
        QStringList metrics=selected.split(',',Qt::KeepEmptyParts);
        if(metrics.isEmpty())return "Select at least one measurement";
        for(const auto& m:metrics)if(!allowed.contains(m.trimmed()))return "Unknown measurement: "+m;
    }
    for(const auto &key:{"initialCsv","sequenceCsv"}){
        const auto path=str(cfg,key);
        if(!path.isEmpty()&&!QFileInfo::exists(path))return "Input CSV does not exist: "+path;
    }
    // Keep preview and GUI estimates consistent with the batch executable's default caps.
    for(auto side:sizes.values) for(const auto& g:geos) {
        const bool three=(g.startsWith("cubic") || g=="fcc12");
        const auto count=static_cast<quint64>(side)*side*(three?side:1);
        if(count>2000000ULL) return "A lattice exceeds the 2,000,000-cell safety limit";
    }
    const auto configs=static_cast<quint64>(geos.size())*sizes.values.size()*thresholds.values.size();
    if(configs>50000000ULL/static_cast<quint64>(trials)/static_cast<quint64>(adds))return "Batch exceeds 50 million additions; reduce the sweep";
    if(str(cfg,"outputRoot").isEmpty())return "Enter an output directory";
    return {};
}
bool BatchController::startBatch(const QVariantMap &cfg) {
    if(running())return false;
    const auto issue=validate(cfg);
    if(!issue.isEmpty()){status_=issue;emit changed();return false;}
    const QFileInfo program(QCoreApplication::applicationDirPath()+QDir::separator()+
#ifdef Q_OS_WIN
        QStringLiteral("sandpile_batch.exe")
#else
        QStringLiteral("sandpile_batch")
#endif
    );
    if(!program.isFile()){status_="Cannot find "+program.filePath()+". Build the batch target alongside the GUI.";emit changed();return false;}
    const QDir root(QDir::current().absoluteFilePath(str(cfg,"outputRoot")));
    if(!root.exists()&&!QDir().mkpath(root.absolutePath())){status_="Cannot create output parent directory";emit changed();return false;}
    const QString batchName="batch_"+QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz")+"_"+QUuid::createUuid().toString(QUuid::WithoutBraces).left(6);
    outputPath_=root.filePath(batchName);
    stopFile_=QDir(QDir::tempPath()).filePath("sandpile_stop_"+QUuid::createUuid().toString(QUuid::WithoutBraces)+".flag");
    cleanupFlag();
    QStringList args={"--geometries",chosenGeometries(cfg).join(','),"--sizes",str(cfg,"sizes"),"--thresholds",str(cfg,"thresholds"),
        "--trials",str(cfg,"trials"),"--additions",str(cfg,"additions"),
        "--initial-excess-min",str(cfg,"excessMin"),"--initial-excess-max",str(cfg,"excessMax"),
        "--seed",str(cfg,"seed"),"--save-every",str(cfg,"saveEvery"),
        "--progress-trials",str(cfg,"progressTrials","250"),"--progress-ms",str(cfg,"progressMs","500"),
        "--live-analytics",str(cfg,"liveAnalytics","false")=="true"?"1":"0",
        "--analytics-ms",str(cfg,"analyticsMs","1500"),
        "--threshold-mode",str(cfg,"thresholdMode","absolute"),
        "--algorithm",str(cfg,"algorithm","active"),"--output-mode",str(cfg,"outputMode","compact"),
        "--metrics",str(cfg,"metrics","all"),"--max-memory-mib",str(cfg,"maxMemoryMiB","1024"),
        "--stop-file",stopFile_,"--output",outputPath_};
    if(!str(cfg,"initialCsv").isEmpty())args<<"--initial-csv"<<QFileInfo(str(cfg,"initialCsv")).absoluteFilePath();
    if(!str(cfg,"sequenceCsv").isEmpty())args<<"--sequence-csv"<<QFileInfo(str(cfg,"sequenceCsv")).absoluteFilePath();
    currentCompleted_=overallCompleted_=0;currentTotal_=num(cfg,"additions",0);
    const auto geos=chosenGeometries(cfg);
    const auto sizes=parseValues(str(cfg,"sizes"),true,3,10000);
    const auto thresholds=parseValues(str(cfg,"thresholds"),true,1,1000000000);
    overallTotal_=static_cast<qint64>(geos.size())*sizes.values.size()*thresholds.values.size()*num(cfg,"trials",1)*num(cfg,"additions",0);
    cancelPending_=false;buffer_.clear();logText_.clear();analytics_.clear();emit analyticsChanged();status_="Starting simulation…";
    process_.setProgram(program.absoluteFilePath());process_.setArguments(args);
    process_.setWorkingDirectory(QCoreApplication::applicationDirPath());
    process_.start();emit changed();return true;
}
void BatchController::stopBatch() {
    if(!running()||cancelPending_)return;
    QFile flag(stopFile_);
    if(!flag.open(QIODevice::WriteOnly)){appendLog("Unable to write cancellation request: "+flag.errorString());return;}
    flag.write("stop\n");flag.close();
    cancelPending_=true;status_="Cancellation requested (checking during stabilization/avalanche)…";emit changed();
}
void BatchController::cleanupFlag(){if(!stopFile_.isEmpty())QFile::remove(stopFile_);}
void BatchController::consumeOutput(const QByteArray &bytes) {
    buffer_+=bytes;
    int pos;
    while((pos=buffer_.indexOf('\n'))>=0){
        const QByteArray line=buffer_.left(pos);buffer_.remove(0,pos+1);
        acceptLine(QString::fromUtf8(line).trimmed());
    }
    if(buffer_.size()>2097152){appendLog("Unusually large process output; truncating a partial line");buffer_.clear();}
}
void BatchController::acceptLine(const QString &line) {
    if(line.isEmpty())return;
    if(line.startsWith("SP_ANALYTICS ")){
        const auto json=QJsonDocument::fromJson(line.mid(13).toUtf8());
        if(json.isObject()){analytics_=json.object().toVariantMap();emit analyticsChanged();}
        return;
    }
    if(line.startsWith("SP_PHASE ")){
        static const QRegularExpression phaseFields("(\\w+)=(\\w+)");
        QHash<QString,QString> values;
        auto matches=phaseFields.globalMatch(line);
        while(matches.hasNext()){const auto m=matches.next();values.insert(m.captured(1),m.captured(2));}
        const bool finished=values.value("phase")=="stabilized";
        if(!cancelPending_){
            status_=QString("%1 · Configuration %2/%3 · trial %4/%5 · %6 rounds · %7 topplings · %8 s")
                .arg(finished?QStringLiteral("Stabilized"):QStringLiteral("Stabilizing (time remaining unknown)"))
                .arg(values.value("config")).arg(values.value("configurations"))
                .arg(values.value("trial")).arg(values.value("trials"))
                .arg(values.value("rounds")).arg(values.value("topplings"))
                .arg(QString::number(values.value("elapsed_ms").toDouble()/1000.0,'f',1));
        }
        emit changed();
        return;
    }
    if(line.startsWith("SP_PROGRESS ")){
        static const QRegularExpression fields("(\\w+)=(\\d+)");
        QHash<QString,qint64> values;
        auto matches=fields.globalMatch(line);
        while(matches.hasNext()){auto match=matches.next();values.insert(match.captured(1),match.captured(2).toLongLong());}
        overallCompleted_=values.value("overall",overallCompleted_);
        overallTotal_=values.value("overall_total",overallTotal_);
        currentCompleted_=values.value("current",currentCompleted_);
        currentTotal_=values.value("current_total",currentTotal_);
        if(!cancelPending_)status_=QString("Configuration %1/%2 · trial %3/%4")
            .arg(values.value("config")).arg(values.value("configurations"))
            .arg(values.value("trial")).arg(values.value("trials"));
        emit changed();
    }else appendLog(line);
}
void BatchController::appendLog(const QString &line){
    if(!logText_.isEmpty())logText_+='\n';logText_+=line;
    if(logText_.size()>18000)logText_=logText_.right(15000);
    emit changed();
}

QString BatchController::saveConfiguration(const QVariantMap &config,const QString& path) const {
    if(running())return "Cannot change configuration while batch is running";
    if(path.trimmed().isEmpty())return "Specify a JSON configuration file path";
    const auto issue=validate(config);if(!issue.isEmpty())return issue;
    QFile file(path);
    if(!file.open(QIODevice::WriteOnly|QIODevice::Truncate))return "Cannot write JSON: "+file.errorString();
    auto bytes=QJsonDocument(QJsonObject::fromVariantMap(config)).toJson(QJsonDocument::Indented);
    if(file.write(bytes)!=bytes.size())return "Could not write complete JSON configuration";
    return {};
}
QVariantMap BatchController::loadConfiguration(const QString& path) const {
    if(running())return {{"__error","Cannot load configuration while batch is running"}};
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly))return {{"__error","Cannot read JSON: "+file.errorString()}};
    QJsonParseError err;
    const auto json=QJsonDocument::fromJson(file.readAll(),&err);
    if(err.error!=QJsonParseError::NoError||!json.isObject())return {{"__error","Invalid configuration JSON"}};
    auto result=json.object().toVariantMap();
    const auto issue=validate(result);
    if(!issue.isEmpty())return {{"__error",issue}};
    return result;
}

QVariantList BatchController::loadReferenceCsv(const QString& path) const {
    QVariantList points;
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly|QIODevice::Text))return points;
    QTextStream reader(&file);
    bool header=true;
    while(!reader.atEnd()){
        const auto line=reader.readLine().trimmed();if(line.isEmpty())continue;
        if(header){header=false;continue;}
        const auto cols=line.split(',');if(cols.size()!=2){points.clear();return points;}
        bool a=false,b=false;
        const auto x=cols[0].trimmed().toDouble(&a),y=cols[1].trimmed().toDouble(&b);
        if(!a||!b||x<0||y<0){points.clear();return points;}
        points.append(QVariantList{x,y});
        if(points.size()>100000){points.clear();return points;}
    }
    return points;
}
