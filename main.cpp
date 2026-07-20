#include <QApplication>
#include <QFont>

#include "core/graph.h"
#include "data/networkdata.h"
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QFont appFont(QStringLiteral("Microsoft YaHei UI"));
    appFont.setPointSize(10);
    QApplication::setFont(appFont);

    Graph graph;
    NetworkData::buildDemoNetwork(graph);

    MainWindow window(graph);

    // 最大化显示，但不会隐藏任务栏和标题栏
    window.showMaximized();

    return app.exec();
}
