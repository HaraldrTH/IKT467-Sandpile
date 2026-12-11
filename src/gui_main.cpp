#include "BatchController.hpp"
#include "VisualController.hpp"
#include "VisualSequenceController.hpp"
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QUrl>
#include <QQuickStyle>

int main(int argc, char **argv) {
    QQuickStyle::setStyle("Basic");
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationDisplayName("Sandpile Laboratory");
    BatchController controller;
    VisualController visual;
    VisualSequenceController visualSequence(&visual);
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("batch", &controller);
    engine.rootContext()->setContextProperty("visual", &visual);
    engine.rootContext()->setContextProperty("visualSequence", &visualSequence);
    engine.load(QUrl(QStringLiteral("qrc:/ui/Main.qml")));
    if(engine.rootObjects().isEmpty()) return 1;
    return app.exec();
}
