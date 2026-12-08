#include "TestManager.h"
#include <algorithm>

TestManager::TestManager() {}

void TestManager::addTest(const QuizTest &test) {
    m_tests.append(test);
}

void TestManager::removeTest(int index) {
    if (index >= 0 && index < m_tests.size()) {
        m_tests.removeAt(index);
    }
}

void TestManager::updateTest(int index, const QuizTest &test) {
    if (index >= 0 && index < m_tests.size()) {
        m_tests[index] = test;
    }
}

QList<QuizTest> TestManager::getTests() const {
    return m_tests;
}

void TestManager::setTests(const QList<QuizTest> &tests) {
    m_tests = tests;
}

QList<QuizTest> TestManager::searchTests(const QString &query) const {
    if (query.isEmpty()) return m_tests;
    
    QList<QuizTest> results;
    for (const auto &test : m_tests) {
        if (test.getTitle().contains(query, Qt::CaseInsensitive) || 
            test.getCategory().contains(query, Qt::CaseInsensitive)) {
            results.append(test);
        }
    }
    return results;
}

QList<QuizTest> TestManager::filterByCategory(const QString &category) const {
    if (category.isEmpty() || category == "Wszystkie") return m_tests;

    QList<QuizTest> results;
    for (const auto &test : m_tests) {
        if (test.getCategory().compare(category, Qt::CaseInsensitive) == 0) {
            results.append(test);
        }
    }
    return results;
}

void TestManager::sortByTitle() {
    std::sort(m_tests.begin(), m_tests.end(), [](const QuizTest &a, const QuizTest &b) {
        return a.getTitle().localeAwareCompare(b.getTitle()) < 0;
    });
}

void TestManager::sortByQuestionCount() {
    std::sort(m_tests.begin(), m_tests.end(), [](const QuizTest &a, const QuizTest &b) {
        return a.getQuestionCount() > b.getQuestionCount(); // Od największego
    });
}