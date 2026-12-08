#ifndef QUESTION_H
#define QUESTION_H

#include <QString>
#include <QStringList>
#include <QVector>
#include <QJsonObject>

class Question {
public:
    Question();
    Question(const QString &text, const QString &imagePath, const QStringList &answers, 
             const QVector<QString> &answerImages, const QVector<int> &correctIndices, const QString &explanation);

    // Getters
    QString getQuestionText() const;
    QString getQuestionImagePath() const;
    QStringList getAnswers() const;
    QVector<QString> getAnswerImagePaths() const;
    QVector<int> getCorrectAnswerIndices() const;
    QString getExplanation() const;

    // Setters
    void setQuestionText(const QString &text);
    void setQuestionImagePath(const QString &path);
    void setAnswers(const QStringList &answers);
    void setAnswerImagePaths(const QVector<QString> &paths);
    void setCorrectAnswerIndices(const QVector<int> &indices);
    void setExplanation(const QString &explanation);

    // Serializacja JSON (do zapisu stanu)
    QJsonObject toJson() const;
    static Question fromJson(const QJsonObject &json);

private:
    QString m_questionText;
    QString m_questionImagePath;
    QStringList m_answers;
    QVector<QString> m_answerImagePaths;
    QVector<int> m_correctAnswerIndices;
    QString m_explanation;
};

#endif // QUESTION_H