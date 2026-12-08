#ifndef QUIZTEST_H
#define QUIZTEST_H

#include <QString>
#include <QList>
#include <QJsonObject>
#include "Question.h"

class QuizTest {
public:
    QuizTest();
    QuizTest(const QString &id, const QString &title, const QString &category);

    // Getters
    QString getTestId() const;
    QString getTitle() const;
    QString getCategory() const;
    QList<Question> getQuestions() const;

    // Setters
    void setTestId(const QString &id);
    void setTitle(const QString &title);
    void setCategory(const QString &category);

    // Operacje na pytaniach w teście
    void addQuestion(const Question &question);
    void removeQuestion(int index);
    void updateQuestion(int index, const Question &question);
    int getQuestionCount() const;

    // Serializacja JSON
    QJsonObject toJson() const;
    static QuizTest fromJson(const QJsonObject &json);

private:
    QString m_testId;
    QString m_title;
    QString m_category;
    QList<Question> m_questions;
};

#endif // QUIZTEST_H