#include <QApplication>
#include <QFont>

#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("OLLAMA DESKTOP"));
    app.setOrganizationName(QStringLiteral("OllamaDesktop"));
    app.setApplicationVersion(QStringLiteral("1.0"));

    // Prefer a clean modern font if available
    QFont font(QStringLiteral("Inter"));
    if (!font.exactMatch())
        font = QFont(QStringLiteral("Noto Sans"));
    if (!font.exactMatch())
        font = QFont(QStringLiteral("Segoe UI"));
    font.setPointSize(11);
    app.setFont(font);

    MainWindow window;
    window.show();

    return app.exec();
}
