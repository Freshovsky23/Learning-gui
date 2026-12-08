#include <QApplication>
#include <QMessageBox>
#include "ui/MainWindow.h"
#include "services/StorageService.h"
#include "services/TestManager.h"

int main(int argc, char *argv[]) {
#ifdef Q_OS_ANDROID
    qputenv("QT_QUICK_BACKEND", "software");
    QCoreApplication::setAttribute(Qt::AA_UseSoftwareOpenGL);
#endif

    QApplication app(argc, argv);

    TestManager testManager;

    // Odczyt testów z bazy PostgreSQL przez FastAPI (z automatycznym fallbackiem na lokalny cache JSON)
    QList<QuizTest> loadedTests;
    QString apiError;
    if (StorageService::fetchTestsFromApi(loadedTests, apiError)) {
        testManager.setTests(loadedTests);
    } else {
        QMessageBox::warning(
            nullptr,
            "Brak połączenia z bazą",
            "Nie udało się pobrać testów z serwera API (" + StorageService::apiBaseUrl() + ").\n\n" + apiError
        );
    }

    MainWindow mainWindow(testManager);
#ifndef Q_OS_ANDROID
    mainWindow.resize(800, 600);
#endif
    mainWindow.show();

    return app.exec();
}