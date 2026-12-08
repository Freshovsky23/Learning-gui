#include <QtTest/QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QTextStream>
#include <QImage>
#include <QPixmap>
#include <QTcpServer>
#include <QTcpSocket>

#include "models/Question.h"
#include "models/QuizTest.h"
#include "services/StorageService.h"

// Prosty lokalny mock serwera HTTP do testowania StorageService bez Dockera
class MockApiServer : public QObject {
    Q_OBJECT
public:
    QTcpServer server;
    int statusCode = 200;
    QByteArray responseBody = "[]";

    bool start() {
        connect(&server, &QTcpServer::newConnection, this, [this]() {
            while (QTcpSocket *sock = server.nextPendingConnection()) {
                connect(sock, &QTcpSocket::readyRead, sock, [this, sock]() {
                    sock->readAll();
                    QByteArray resp = "HTTP/1.1 " + QByteArray::number(statusCode) + " OK\r\n"
                                    + "Content-Type: application/json\r\n"
                                    + "Content-Length: " + QByteArray::number(responseBody.size()) + "\r\n"
                                    + "Connection: close\r\n\r\n"
                                    + responseBody;
                    sock->write(resp);
                    sock->flush();
                    sock->disconnectFromHost();
                });
                connect(sock, &QTcpSocket::disconnected, sock, &QTcpSocket::deleteLater);
            }
        });
        return server.listen(QHostAddress::LocalHost, 0);
    }

    QString baseUrl() const {
        return QString("http://127.0.0.1:%1").arg(server.serverPort());
    }
};

class QuizAppTests : public QObject {
    Q_OBJECT

private slots:
    // 1. Pełny test modeli Question i QuizTest
    void testModelsFullState() {
        Question qFull("Treść", "img.png", {"A", "B"}, {"a.png", "b.png"}, {0, 1}, "Opis");
        QCOMPARE(qFull.getQuestionText(), QString("Treść"));
        QCOMPARE(qFull.getQuestionImagePath(), QString("img.png"));
        QCOMPARE(qFull.getAnswerImagePaths().size(), 2);
        QCOMPARE(qFull.getExplanation(), QString("Opis"));

        qFull.setQuestionImagePath("img2.png");
        qFull.setAnswerImagePaths({"c.png"});
        QCOMPARE(qFull.getQuestionImagePath(), QString("img2.png"));
        QCOMPARE(qFull.getAnswerImagePaths().size(), 1);

        QuizTest test("id-1", "Test C++", "Programowanie");
        QCOMPARE(test.getTestId(), QString("id-1"));
        QCOMPARE(test.getCategory(), QString("Programowanie"));
        QCOMPARE(test.getQuestionCount(), 0);

        test.setTestId("id-2");
        QCOMPARE(test.getTestId(), QString("id-2"));

        test.addQuestion(qFull);
        QCOMPARE(test.getQuestionCount(), 1);

        // Edycja i usunięcie (również poza zakresem — edge cases)
        qFull.setQuestionText("Zmienione");
        test.updateQuestion(0, qFull);
        test.updateQuestion(99, qFull);
        QCOMPARE(test.getQuestions().first().getQuestionText(), QString("Zmienione"));

        test.removeQuestion(99);
        test.removeQuestion(0);
        QCOMPARE(test.getQuestionCount(), 0);
    }

    // 2. Testy JSON (zapis, odczyt, uszkodzony JSON, brak pliku)
    void testJsonRoundTripAndErrors() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString jsonPath = tempDir.filePath("cache_test.json");

        QuizTest t("10", "Qt 6", "GUI");
        Question q("Co łączy widżety?", "", {"Sygnały i sloty", "Goto"}, {}, {0}, "connect");
        t.addQuestion(q);

        QList<QuizTest> toSave = {t};
        QVERIFY(StorageService::saveToJson(jsonPath, toSave));

        QList<QuizTest> loaded;
        QVERIFY(StorageService::loadFromJson(jsonPath, loaded));
        QCOMPARE(loaded.size(), 1);
        QCOMPARE(loaded[0].getTitle(), QString("Qt 6"));

        // Uszkodzony JSON
        const QString badJson = tempDir.filePath("bad.json");
        QFile f(badJson);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{to nie jest poprawny json");
        f.close();

        QList<QuizTest> outBad;
        QVERIFY(!StorageService::loadFromJson(badJson, outBad));
        QVERIFY(!StorageService::loadFromJson(tempDir.filePath("brak.json"), outBad));
    }

    // 3. Testy obrazków Base64 i loadPixmap
    void testImageBase64AndPixmap() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString imgPath = tempDir.filePath("pixel.png");

        QImage img(4, 4, QImage::Format_RGB32);
        img.fill(Qt::red);
        QVERIFY(img.save(imgPath, "PNG"));

        QString b64 = StorageService::encodeImageToBase64(imgPath);
        QVERIFY(!b64.isEmpty());
        QCOMPARE(StorageService::encodeImageToBase64("base64:" + b64), b64);
        QVERIFY(StorageService::encodeImageToBase64("").isEmpty());

        QVERIFY(!StorageService::loadPixmap(imgPath).isNull());
        QVERIFY(!StorageService::loadPixmap("base64:" + b64).isNull());
        QVERIFY(!StorageService::loadPixmap(b64).isNull());
        QVERIFY(StorageService::loadPixmap("").isNull());
    }

    // 4. Testy REST API przez lokalny MockApiServer (GET, POST, PUT, DELETE + błąd 500)
    void testApiCrudWithMockServer() {
        MockApiServer mock;
        QVERIFY(mock.start());
        StorageService::setApiBaseUrl(mock.baseUrl());
        QCOMPARE(StorageService::apiBaseUrl(), mock.baseUrl());

        // GET /tests (200 OK)
        mock.statusCode = 200;
        mock.responseBody = R"([
            {
                "id": 42,
                "title": "Mock Test",
                "category": "API",
                "questions": [
                    {
                        "question_text": "Działa?",
                        "image_base64": "",
                        "answers": ["Tak", "Nie"],
                        "correct_indices": [0],
                        "explanation": "OK"
                    }
                ]
            }
        ])";

        QList<QuizTest> fetched;
        QString err;
        QVERIFY(StorageService::fetchTestsFromApi(fetched, err));
        QCOMPARE(fetched.size(), 1);
        QCOMPARE(fetched[0].getTitle(), QString("Mock Test"));
        QCOMPARE(fetched[0].getQuestions()[0].getCorrectAnswerIndices(), QVector<int>({0}));

        // POST /tests (201 Created)
        mock.statusCode = 201;
        mock.responseBody = R"({"id": 99})";
        QuizTest created = fetched[0];
        QVERIFY(StorageService::createTestInApi(created, err));
        QCOMPARE(created.getTestId(), QString("99"));

        // PUT /tests/99 (200 OK)
        mock.statusCode = 200;
        mock.responseBody = R"({"id": 99})";
        QVERIFY(StorageService::updateTestInApi(created, err));

        // DELETE /tests/99 (200 OK)
        QVERIFY(StorageService::deleteTestFromApi("99", err));

        // Błąd serwera 500 (Error handling)
        mock.statusCode = 500;
        mock.responseBody = R"({"detail": "Internal error"})";
        QVERIFY(!StorageService::createTestInApi(created, err));
        QVERIFY(!StorageService::updateTestInApi(created, err));
        QVERIFY(!StorageService::deleteTestFromApi("99", err));

        // GET przy błędzie 500 -> fallback do lokalnego cache offline
        QList<QuizTest> offlineFetched;
        QVERIFY(StorageService::fetchTestsFromApi(offlineFetched, err));
    }

    // 5. Test parametryzowany CSV (Happy Path, pytanie otwarte + wszystkie gałęzie błędów)
    void testImportCsv_data() {
        QTest::addColumn<QString>("csvContent");
        QTest::addColumn<bool>("expectedSuccess");
        QTest::addColumn<int>("expectedQuestionCount");

        QTest::newRow("happy_path")
            << "\nPytanie 1;;A;B;0;Opis\nPytanie 2;;A;B;C;0,2;Opis 2\n"
            << true << 2;
        QTest::newRow("open_question_valid")
            << "Wpisz protokół;;TCP;0;Opis\n"
            << true << 1;
        QTest::newRow("too_few_columns")
            << "Tylko;dwie\n"
            << false << 0;
        QTest::newRow("no_answers")
            << "Pytanie;;;;0;Opis\n"
            << false << 0;
        QTest::newRow("index_out_of_range")
            << "Zły indeks;;Tak;Nie;5;Błąd\n"
            << false << 0;
        QTest::newRow("non_numeric_index")
            << "Zły indeks;;Tak;Nie;abc;Błąd\n"
            << false << 0;
        QTest::newRow("empty_question_and_image")
            << ";;Tak;Nie;0;Opis\n"
            << false << 0;
        QTest::newRow("empty_file")
            << ""
            << false << 0;
    }

    void testImportCsv() {
        QFETCH(QString, csvContent);
        QFETCH(bool, expectedSuccess);
        QFETCH(int, expectedQuestionCount);

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString csvPath = tempDir.filePath("input.csv");

        QFile f(csvPath);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
        QTextStream out(&f);
        out << csvContent;
        f.close();

        QuizTest outTest;
        QString error;
        const bool ok = StorageService::importFromCsv(csvPath, outTest, error);

        QCOMPARE(ok, expectedSuccess);
        if (expectedSuccess) {
            QCOMPARE(outTest.getQuestions().size(), expectedQuestionCount);
        } else {
            QVERIFY(!error.isEmpty());
        }
    }

    void testImportCsvMissingFile() {
        QuizTest outTest;
        QString error;
        QVERIFY(!StorageService::importFromCsv("C:/nie_ma_takiego_pliku.csv", outTest, error));
        QVERIFY(!error.isEmpty());
    }
};

QTEST_MAIN(QuizAppTests)
#include "test_quizapp.moc"