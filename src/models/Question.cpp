#include "Question.h"
#include <QJsonArray>

Question::Question() {}

Question::Question(const QString &text, const QString &imagePath, const QStringList &answers,
                   const QVector<QString> &answerImages, const QVector<int> &correctIndices, const QString &explanation)
    : m_questionText(text), m_questionImagePath(imagePath), m_answers(answers),
      m_answerImagePaths(answerImages), m_correctAnswerIndices(correctIndices), m_explanation(explanation) {}

QString Question::getQuestionText() const { return m_questionText; }
QString Question::getQuestionImagePath() const { return m_questionImagePath; }
QStringList Question::getAnswers() const { return m_answers; }
QVector<QString> Question::getAnswerImagePaths() const { return m_answerImagePaths; }
QVector<int> Question::getCorrectAnswerIndices() const { return m_correctAnswerIndices; }
QString Question::getExplanation() const { return m_explanation; }

void Question::setQuestionText(const QString &text) { m_questionText = text; }
void Question::setQuestionImagePath(const QString &path) { m_questionImagePath = path; }
void Question::setAnswers(const QStringList &answers) { m_answers = answers; }
void Question::setAnswerImagePaths(const QVector<QString> &paths) { m_answerImagePaths = paths; }
void Question::setCorrectAnswerIndices(const QVector<int> &indices) { m_correctAnswerIndices = indices; }
void Question::setExplanation(const QString &explanation) { m_explanation = explanation; }

QJsonObject Question::toJson() const {
    QJsonObject json;
    json["questionText"] = m_questionText;
    json["questionImagePath"] = m_questionImagePath;
    
    QJsonArray answersArray;
    for (const QString &ans : m_answers) {
        answersArray.append(ans);
    }
    json["answers"] = answersArray;

    QJsonArray answerImagesArray;
    for (const QString &img : m_answerImagePaths) {
        answerImagesArray.append(img);
    }
    json["answerImagePaths"] = answerImagesArray;

    QJsonArray correctIndicesArray;
    for (int idx : m_correctAnswerIndices) {
        correctIndicesArray.append(idx);
    }
    json["correctAnswerIndices"] = correctIndicesArray;

    json["explanation"] = m_explanation;
    return json;
}

Question Question::fromJson(const QJsonObject &json) {
    Question q;
    q.setQuestionText(json["questionText"].toString());
    q.setQuestionImagePath(json["questionImagePath"].toString());

    QJsonArray answersArray = json["answers"].toArray();
    QStringList answers;
    for (auto val : answersArray) {
        answers.append(val.toString());
    }
    q.setAnswers(answers);

    QJsonArray answerImagesArray = json["answerImagePaths"].toArray();
    QVector<QString> answerImages;
    for (auto val : answerImagesArray) {
        answerImages.append(val.toString());
    }
    q.setAnswerImagePaths(answerImages);

    // Obsługa nowej tablicy w JSON (z zachowaniem wstecznej kompatybilności ze starym polem pojedynczego indeksu)
    QVector<int> correctIndices;
    if (json.contains("correctAnswerIndices")) {
        QJsonArray correctIndicesArray = json["correctAnswerIndices"].toArray();
        for (auto val : correctIndicesArray) {
            correctIndices.append(val.toInt());
        }
    } else if (json.contains("correctAnswerIndex")) {
        // Obsługa starych zapisów JSON, jeśli gdzieś jeszcze zostały
        correctIndices.append(json["correctAnswerIndex"].toInt());
    }
    q.setCorrectAnswerIndices(correctIndices);

    q.setExplanation(json["explanation"].toString());
    return q;
}