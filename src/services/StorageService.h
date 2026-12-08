#ifndef STORAGESERVICE_H
#define STORAGESERVICE_H

#include <QString>
#include <QList>
#include <QPixmap>
#include "../models/QuizTest.h"

class StorageService {
public:
    // Konfiguracja adresu API (Windows: 127.0.0.1:8000, Emulator Androida: 10.0.2.2:8000)
    static QString apiBaseUrl();
    static void setApiBaseUrl(const QString &url);

    // Komunikacja z Dockerem (FastAPI + PostgreSQL)
    static bool fetchTestsFromApi(QList<QuizTest> &outTests, QString &errorString);
    static bool createTestInApi(QuizTest &test, QString &errorString);
    static bool updateTestInApi(QuizTest &test, QString &errorString);
    static bool deleteTestFromApi(const QString &testId, QString &errorString);

    // Obsługa zdjęć (ścieżka z dysku <-> Base64 z bazy)
    static QString encodeImageToBase64(const QString &pathOrBase64);
    static QPixmap loadPixmap(const QString &pathOrBase64);

    // Dotychczasowy lokalny JSON (zostaje jako backup)
    static bool saveToJson(const QString &filePath, const QList<QuizTest> &tests);
    static bool loadFromJson(const QString &filePath, QList<QuizTest> &tests);

    // Import pytań z pliku CSV
    static bool importFromCsv(const QString &filePath, QuizTest &outTest, QString &errorString);
};

#endif // STORAGESERVICE_H