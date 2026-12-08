#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTableWidget>
#include <QPushButton>
#include <QLineEdit>
#include <QLabel>
#include <QComboBox>
#include "../services/TestManager.h"

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(TestManager &manager, QWidget *parent = nullptr);
    ~MainWindow();

    TestManager& getTestManager();

private slots:
    void onAddTestClicked();
    void onEditTestClicked();
    void onDeleteTestClicked();
    void onImportCsvClicked();
    void onSearchTextChanged(const QString &text);
    void onFilterOrSortChanged();
    void onStartQuizClicked();
    void onStartFlashcardsClicked();

private:
    void setupUi();
    void refreshTable();
    void updateCategoryFilter();
    int findSelectedTestIndex() const;
    bool openQuestionEditorDialog(const QString &dialogTitle, Question &question, bool isEditing);
    void applyStyles();

    TestManager &m_testManager;

    // Kontrolki interfejsu (GUI)
    QTableWidget *m_tableWidget;
    QLineEdit *m_searchLineEdit;
    QComboBox *m_categoryFilterCombo;
    QComboBox *m_sortCombo;
    QPushButton *m_addTestButton;
    QPushButton *m_editTestButton;
    QPushButton *m_deleteTestButton;
    QPushButton *m_importCsvButton;
    QPushButton *m_quizButton;
    QPushButton *m_flashcardButton;
};

#endif // MAINWINDOW_H