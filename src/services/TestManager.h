#ifndef TESTMANAGER_H
#define TESTMANAGER_H

#include <QList>
#include <QString>
#include "../models/QuizTest.h"

class TestManager {
public:
    TestManager();

    // Podstawowe operacje CRUD
    void addTest(const QuizTest &test);
    void removeTest(int index);
    void updateTest(int index, const QuizTest &test);
    QList<QuizTest> getTests() const;
    void setTests(const QList<QuizTest> &tests);
    
    // Wyszukiwanie, filtrowanie i sortowanie (Wymóg instrukcji)
    QList<QuizTest> searchTests(const QString &query) const;
    QList<QuizTest> filterByCategory(const QString &category) const;
    void sortByTitle();
    void sortByQuestionCount();

private:
    QList<QuizTest> m_tests;
};

#endif // TESTMANAGER_H