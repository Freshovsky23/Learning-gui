#include "StorageService.h"
#include <QFile>
#include <QDir>
#include <QStandardPaths>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QTextStream>
#include <QRegularExpression>
#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>
#include <QDebug>

namespace {
QString g_customApiUrl;

QString localCacheFilePath() {
    QString dirPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir dir(dirPath);
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    return dir.filePath("tests_cache.json");
}

QByteArray sendHttpRequest(const QString &method,
                           const QString &endpoint,
                           const QByteArray &body,
                           int &httpStatusOut,
                           QString &errorOut) {
    QNetworkAccessManager nam;
    QUrl url(StorageService::apiBaseUrl() + endpoint);
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    QNetworkReply *reply = nullptr;
    if (method == "GET") {
        reply = nam.get(req);
    } else if (method == "POST") {
        reply = nam.post(req, body);
    } else if (method == "PUT") {
        reply = nam.put(req, body);
    } else if (method == "DELETE") {
        reply = nam.deleteResource(req);
    }

    if (!reply) {
        errorOut = QString("Nieobsługiwana metoda HTTP: %1").arg(method);
        return {};
    }

    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    bool timedOut = false;

    QObject::connect(&timeout, &QTimer::timeout, [&]() {
        timedOut = true;
        reply->abort();
    });
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);

    timeout.start(10000); // 10 s (zapas na większe zdjęcia)
    loop.exec();
    timeout.stop();

    httpStatusOut = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    QByteArray responseData = reply->readAll();

    if (timedOut) {
        errorOut = QString("Przekroczono czas połączenia z API (%1). Sprawdź, czy serwer backendu działa.")
                       .arg(StorageService::apiBaseUrl());
    } else if (reply->error() != QNetworkReply::NoError) {
        errorOut = QString("Błąd API (HTTP %1): %2").arg(httpStatusOut).arg(reply->errorString());
    }

    reply->deleteLater();
    return responseData;
}
} // namespace

QString StorageService::apiBaseUrl() {
    if (!g_customApiUrl.isEmpty()) {
        return g_customApiUrl;
    }
#ifdef Q_OS_ANDROID
    // Android Emulator: http://10.0.2.2:8000
    // Physical device (Wi-Fi / hotspot): replace with your PC's local IPv4, e.g. http://192.168.1.50:8000
    return QStringLiteral("http://10.0.2.2:8000");
#else
    return QStringLiteral("http://127.0.0.1:8000");
#endif
}

void StorageService::setApiBaseUrl(const QString &url) {
    g_customApiUrl = url.trimmed();
    while (g_customApiUrl.endsWith('/')) {
        g_customApiUrl.chop(1);
    }
}

QString StorageService::encodeImageToBase64(const QString &pathOrBase64) {
    QString clean = pathOrBase64.trimmed();
    if (clean.startsWith('"') && clean.endsWith('"') && clean.size() >= 2) {
        clean = clean.mid(1, clean.size() - 2).trimmed();
    }
    if (clean.isEmpty()) {
        return {};
    }
    if (clean.startsWith("base64:")) {
        return clean.mid(7);
    }

    QFile file(clean);
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        qWarning() << "Nie udało się odczytać pliku zdjęcia:" << clean;
        return {};
    }
    return QString::fromLatin1(file.readAll().toBase64());
}

QPixmap StorageService::loadPixmap(const QString &pathOrBase64) {
    QPixmap pix;
    QString clean = pathOrBase64.trimmed();
    if (clean.isEmpty()) {
        return pix;
    }

    if (clean.startsWith("base64:")) {
        const QByteArray raw = QByteArray::fromBase64(clean.mid(7).toLatin1());
        pix.loadFromData(raw);
        return pix;
    }

    if (QFile::exists(clean) && pix.load(clean)) {
        return pix;
    }

    const QByteArray raw = QByteArray::fromBase64(clean.toLatin1());
    pix.loadFromData(raw);
    return pix;
}

bool StorageService::fetchTestsFromApi(QList<QuizTest> &outTests, QString &errorString) {
    int status = 0;
    QByteArray data = sendHttpRequest("GET", "/tests", {}, status, errorString);
    if (!errorString.isEmpty() || status != 200) {
        if (errorString.isEmpty()) {
            errorString = QString("Nieoczekiwany kod odpowiedzi serwera: %1").arg(status);
        }
        // Tryb offline: próba wczytania ostatniej zapisanej kopii z lokalnego pliku JSON
        if (loadFromJson(localCacheFilePath(), outTests) && !outTests.isEmpty()) {
            qWarning() << "Brak połączenia z API — wczytano testy z lokalnego cache:" << localCacheFilePath();
            errorString.clear();
            return true;
        }
        return false;
    }

    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isArray()) {
        errorString = "Serwer zwrócił niepoprawny format JSON.";
        return false;
    }

    outTests.clear();
    const QJsonArray testsArray = doc.array();
    for (const auto &testVal : testsArray) {
        const QJsonObject tObj = testVal.toObject();
        QString testId = tObj["id"].isString()
                             ? tObj["id"].toString()
                             : QString::number(tObj["id"].toInt());

        QuizTest test(testId, tObj["title"].toString(), tObj["category"].toString());

        const QJsonArray qArray = tObj["questions"].toArray();
        for (const auto &qVal : qArray) {
            const QJsonObject qObj = qVal.toObject();
            QString qText = qObj["question_text"].toString();
            QString rawBase64 = qObj["image_base64"].toString();
            QString imgField = rawBase64.isEmpty() ? QString() : ("base64:" + rawBase64);

            QStringList answers;
            for (const auto &ansVal : qObj["answers"].toArray()) {
                answers.append(ansVal.toString());
            }

            QVector<int> correctIndices;
            for (const auto &idxVal : qObj["correct_indices"].toArray()) {
                correctIndices.append(idxVal.toInt());
            }

            QString explanation = qObj["explanation"].toString();
            test.addQuestion(Question(qText, imgField, answers, QVector<QString>(), correctIndices, explanation));
        }
        outTests.append(test);
    }

    // Zapisz pobrane testy lokalnie na wypadek uruchomienia offline
    saveToJson(localCacheFilePath(), outTests);

    return true;
}

bool StorageService::createTestInApi(QuizTest &test, QString &errorString) {
    QJsonObject payload;
    payload["title"] = test.getTitle();
    payload["category"] = test.getCategory().isEmpty() ? "Ogólne" : test.getCategory();

    QJsonArray qArray;
    QList<Question> questions = test.getQuestions();
    for (int i = 0; i < questions.size(); ++i) {
        Question q = questions.at(i);
        QString b64 = encodeImageToBase64(q.getQuestionImagePath());

        if (!b64.isEmpty()) {
            q.setQuestionImagePath("base64:" + b64);
            test.updateQuestion(i, q);
        }

        QJsonObject qObj;
        qObj["question_text"] = q.getQuestionText();
        qObj["image_base64"] = b64;

        QJsonArray ansArr;
        for (const QString &ans : q.getAnswers()) {
            ansArr.append(ans);
        }
        qObj["answers"] = ansArr;

        QJsonArray corrArr;
        for (int idx : q.getCorrectAnswerIndices()) {
            corrArr.append(idx);
        }
        qObj["correct_indices"] = corrArr;

        qObj["explanation"] = q.getExplanation();
        qArray.append(qObj);
    }
    payload["questions"] = qArray;

    int status = 0;
    QByteArray response = sendHttpRequest(
        "POST",
        "/tests",
        QJsonDocument(payload).toJson(QJsonDocument::Compact),
        status,
        errorString
    );

    if (!errorString.isEmpty() || (status != 200 && status != 201)) {
        if (errorString.isEmpty()) {
            errorString = QString("Nie udało się zapisać testu w bazie (HTTP %1).").arg(status);
        }
        return false;
    }

    QJsonDocument respDoc = QJsonDocument::fromJson(response);
    if (respDoc.isObject()) {
        QJsonObject obj = respDoc.object();
        QString dbId = obj["id"].isString()
                           ? obj["id"].toString()
                           : QString::number(obj["id"].toInt());
        if (!dbId.isEmpty()) {
            test.setTestId(dbId);
        }
    }

    return true;
}

bool StorageService::updateTestInApi(QuizTest &test, QString &errorString) {
    QJsonObject payload;
    payload["title"] = test.getTitle();
    payload["category"] = test.getCategory().isEmpty() ? "Ogólne" : test.getCategory();

    QJsonArray qArray;
    QList<Question> questions = test.getQuestions();
    for (int i = 0; i < questions.size(); ++i) {
        Question q = questions.at(i);
        QString b64 = encodeImageToBase64(q.getQuestionImagePath());
        if (!b64.isEmpty()) {
            q.setQuestionImagePath("base64:" + b64);
            test.updateQuestion(i, q);
        }

        QJsonObject qObj;
        qObj["question_text"] = q.getQuestionText();
        qObj["image_base64"] = b64;

        QJsonArray ansArr;
        for (const QString &ans : q.getAnswers()) {
            ansArr.append(ans);
        }
        qObj["answers"] = ansArr;

        QJsonArray corrArr;
        for (int idx : q.getCorrectAnswerIndices()) {
            corrArr.append(idx);
        }
        qObj["correct_indices"] = corrArr;

        qObj["explanation"] = q.getExplanation();
        qArray.append(qObj);
    }
    payload["questions"] = qArray;

    int status = 0;
    sendHttpRequest(
        "PUT",
        "/tests/" + test.getTestId(),
        QJsonDocument(payload).toJson(QJsonDocument::Compact),
        status,
        errorString
    );

    if (!errorString.isEmpty() || status != 200) {
        if (errorString.isEmpty()) {
            errorString = QString("Nie udało się zaktualizować testu w bazie (HTTP %1).").arg(status);
        }
        return false;
    }
    return true;
}

bool StorageService::deleteTestFromApi(const QString &testId, QString &errorString) {
    int status = 0;
    sendHttpRequest("DELETE", "/tests/" + testId, {}, status, errorString);
    if (!errorString.isEmpty() || status != 200) {
        if (errorString.isEmpty()) {
            errorString = QString("Nie udało się usunąć testu z bazy (HTTP %1).").arg(status);
        }
        return false;
    }
    return true;
}

bool StorageService::saveToJson(const QString &filePath, const QList<QuizTest> &tests) {
    QJsonArray testsArray;
    for (const auto &test : tests) {
        testsArray.append(test.toJson());
    }

    QJsonDocument doc(testsArray);
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }

    file.write(doc.toJson());
    file.close();
    return true;
}

bool StorageService::loadFromJson(const QString &filePath, QList<QuizTest> &tests) {
    QFile file(filePath);
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        return false;
    }

    QByteArray data = file.readAll();
    file.close();

    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isNull() || !doc.isArray()) {
        return false;
    }

    tests.clear();
    QJsonArray testsArray = doc.array();
    for (auto val : testsArray) {
        tests.append(QuizTest::fromJson(val.toObject()));
    }
    return true;
}

bool StorageService::importFromCsv(const QString &filePath, QuizTest &outTest, QString &errorString) {
    QFile file(filePath);
    if (!file.exists()) {
        errorString = "Wybrany plik CSV nie istnieje.";
        return false;
    }

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        errorString = "Nie udało się otworzyć pliku do odczytu.";
        return false;
    }

    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);

    int lineNumber = 0;
    QList<Question> importedQuestions;

    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        lineNumber++;

        if (line.isEmpty()) continue;

        QStringList fields = line.split(';');
        if (fields.size() < 5) {
            errorString = QString("Błąd struktury w pliku CSV w linijce %1: za mało kolumn.").arg(lineNumber);
            file.close();
            return false;
        }

        QString qText = fields.at(0).trimmed();
        QString qImg = fields.at(1).trimmed();

        QStringList answers;
        for (int i = 2; i < fields.size() - 2; ++i) {
            QString ans = fields.at(i).trimmed();
            if (!ans.isEmpty()) {
                answers.append(ans);
            }
        }

        if (answers.isEmpty()) {
            errorString = QString("Błąd w linijce %1: Pytanie musi mieć co najmniej 1 odpowiedź.").arg(lineNumber);
            file.close();
            return false;
        }

        QString rawIndices = fields.at(fields.size() - 2).trimmed();
        QStringList indexParts = rawIndices.split(QRegularExpression("[,|\\s]+"), Qt::SkipEmptyParts);

        QVector<int> correctIndices;
        bool indicesOk = true;

        for (const QString &part : indexParts) {
            bool ok = false;
            int idx = part.toInt(&ok);
            if (!ok || idx < 0 || idx >= answers.size()) {
                indicesOk = false;
                break;
            }
            correctIndices.append(idx);
        }

        if (!indicesOk || correctIndices.isEmpty()) {
            errorString = QString("Błąd walidacji w linijce %1: niepoprawne indeksy poprawnych odpowiedzi.").arg(lineNumber);
            file.close();
            return false;
        }

        QString explanation = fields.last().trimmed();

        if (qText.isEmpty() && qImg.isEmpty()) {
            errorString = QString("Błąd w linijce %1: Pytanie musi zawierać tekst lub ścieżkę do zdjęcia.").arg(lineNumber);
            file.close();
            return false;
        }

        Question q(qText, qImg, answers, QVector<QString>(), correctIndices, explanation);
        importedQuestions.append(q);
    }

    file.close();

    if (importedQuestions.isEmpty()) {
        errorString = "Plik CSV nie zawiera żadnych poprawnych pytań.";
        return false;
    }

    for (const auto &q : importedQuestions) {
        outTest.addQuestion(q);
    }

    return true;
}