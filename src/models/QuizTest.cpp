#include "QuizTest.h"
#include <QJsonArray>

QuizTest::QuizTest() {}

QuizTest::QuizTest(const QString &id, const QString &title, const QString &category)
    : m_testId(id), m_title(title), m_category(category) {}

QString QuizTest::getTestId() const { return m_testId; }
QString QuizTest::getTitle() const { return m_title; }
QString QuizTest::getCategory() const { return m_category; }
QList<Question> QuizTest::getQuestions() const { return m_questions; }

void QuizTest::setTestId(const QString &id) { m_testId = id; }
void QuizTest::setTitle(const QString &title) { m_title = title; }
void QuizTest::setCategory(const QString &category) { m_category = category; }

void QuizTest::addQuestion(const Question &question) {
    m_questions.append(question);
}

void QuizTest::removeQuestion(int index) {
    if (index >= 0 && index < m_questions.size()) {
        m_questions.removeAt(index);
    }
}

void QuizTest::updateQuestion(int index, const Question &question) {
    if (index >= 0 && index < m_questions.size()) {
        m_questions[index] = question;
    }
}

int QuizTest::getQuestionCount() const {
    return m_questions.size();
}

QJsonObject QuizTest::toJson() const {
    QJsonObject json;
    json["testId"] = m_testId;
    json["title"] = m_title;
    json["category"] = m_category;

    QJsonArray questionsArray;
    for (const Question &q : m_questions) {
        questionsArray.append(q.toJson());
    }
    json["questions"] = questionsArray;
    return json;
}

QuizTest QuizTest::fromJson(const QJsonObject &json) {
    QuizTest test;
    test.setTestId(json["testId"].toString());
    test.setTitle(json["title"].toString());
    test.setCategory(json["category"].toString());

    QJsonArray questionsArray = json["questions"].toArray();
    for (auto val : questionsArray) {
        test.addQuestion(Question::fromJson(val.toObject()));
    }
    return test;
}