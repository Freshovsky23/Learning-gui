#include "MainWindow.h"
#include "../services/StorageService.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QFileDialog>
#include <QInputDialog>
#include <QDialog>
#include <QCheckBox>
#include <QScrollArea>
#include <QListWidget>
#include <QDateTime>
#include <QVector>
#include <QSet>
#include <QPixmap>
#include <QImage>
#include <QBuffer>
#include <QClipboard>
#include <QShortcut>
#include <QKeySequence>
#include <QRandomGenerator>
#include <QApplication>
#include <QGuiApplication>
#include <QInputMethod>
#include <QTimer>
#include <algorithm>
#include <random>
#include <functional>
#include <memory>

namespace {

void hideAndroidKeyboard() {
#ifdef Q_OS_ANDROID
    if (auto *im = QGuiApplication::inputMethod()) {
        im->hide();
    }
#endif
}

class QuizDialog : public QDialog {
public:
    bool quizFinished = false;
    using QDialog::QDialog;

protected:
    void reject() override {
        if (quizFinished) {
            QDialog::reject();
            return;
        }
        auto reply = QMessageBox::question(
            this,
            "Wyjście z quizu",
            "Czy na pewno chcesz przerwać quiz? Postęp nie zostanie zapisany.",
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No
        );
        if (reply == QMessageBox::Yes) {
            QDialog::reject();
        }
    }
};

struct AsyncAnswerRow {
    QCheckBox *checkBox;
    QLineEdit *lineEdit;
    QPushButton *delBtn;
};

void openQuestionEditorAsync(QWidget *parent,
                             const QString &dialogTitle,
                             const Question &initialQuestion,
                             bool isEditing,
                             std::function<void(bool, const Question &)> onFinished) {
    hideAndroidKeyboard();

    QDialog *qDialog = new QDialog(parent);
    qDialog->setAttribute(Qt::WA_DeleteOnClose);
    qDialog->setModal(true);
    qDialog->setWindowTitle(dialogTitle);
#ifdef Q_OS_ANDROID
    if (parent) {
        qDialog->resize(parent->size());
    }
    qDialog->setWindowState(Qt::WindowMaximized);
#else
    qDialog->resize(620, 620);
#endif

    QVBoxLayout *layout = new QVBoxLayout(qDialog);
#ifdef Q_OS_ANDROID
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);
#else
    layout->setContentsMargins(20, 20, 20, 20);
    layout->setSpacing(10);
#endif

    layout->addWidget(new QLabel("<b>Treść pytania:</b>", qDialog));
    QLineEdit *qTextEdit = new QLineEdit(qDialog);
    qTextEdit->setPlaceholderText("Wpisz treść pytania...");
    qTextEdit->setText(initialQuestion.getQuestionText());
    layout->addWidget(qTextEdit);

    layout->addWidget(new QLabel("<b>Zdjęcie do pytania (opcjonalnie — możesz wkleić przez Ctrl+V):</b>", qDialog));
    QHBoxLayout *imgLayout = new QHBoxLayout();
    imgLayout->setSpacing(6);
    QLineEdit *imgPathEdit = new QLineEdit(qDialog);
    imgPathEdit->setPlaceholderText("Brak pliku (wybierz lub wklej Ctrl+V)...");
    imgPathEdit->setReadOnly(true);

    QLabel *imgPreviewLabel = new QLabel(qDialog);
    imgPreviewLabel->setAlignment(Qt::AlignCenter);
    imgPreviewLabel->setMaximumHeight(110);
    imgPreviewLabel->setVisible(false);

    auto currentImageValue = std::make_shared<QString>(initialQuestion.getQuestionImagePath());
    auto updateImagePreview = [currentImageValue, imgPreviewLabel]() {
        if (currentImageValue->isEmpty()) {
            imgPreviewLabel->clear();
            imgPreviewLabel->setVisible(false);
            return;
        }
        QPixmap pix = StorageService::loadPixmap(*currentImageValue);
        if (!pix.isNull()) {
            imgPreviewLabel->setPixmap(pix.scaled(260, 100, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            imgPreviewLabel->setVisible(true);
        } else {
            imgPreviewLabel->setVisible(false);
        }
    };

    if (currentImageValue->startsWith("base64:")) {
        imgPathEdit->setText("[Zdjęcie w bazie]");
    } else {
        imgPathEdit->setText(*currentImageValue);
    }
    updateImagePreview();

#ifdef Q_OS_ANDROID
    QPushButton *browseImgBtn = new QPushButton("Wybierz", qDialog);
    QPushButton *clearImgBtn = new QPushButton("✖", qDialog);
#else
    QPushButton *browseImgBtn = new QPushButton("Wybierz zdjęcie...", qDialog);
    QPushButton *clearImgBtn = new QPushButton("Wyczyść", qDialog);
#endif
    clearImgBtn->setStyleSheet("background-color: #6c757d; color: white;");

    QObject::connect(browseImgBtn, &QPushButton::clicked, qDialog, [qDialog, currentImageValue, imgPathEdit, updateImagePreview]() {
        hideAndroidKeyboard();
        QString filePath = QFileDialog::getOpenFileName(qDialog, "Wybierz obrazek", "", "Obrazy (*.png *.jpg *.jpeg)");
        if (!filePath.isEmpty()) {
            *currentImageValue = filePath;
            imgPathEdit->setText(filePath);
            updateImagePreview();
        }
    });
    QObject::connect(clearImgBtn, &QPushButton::clicked, qDialog, [currentImageValue, imgPathEdit, updateImagePreview]() {
        currentImageValue->clear();
        imgPathEdit->clear();
        updateImagePreview();
    });

    // Wklejanie zdjęcia ze schowka (Ctrl+V)
    QShortcut *pasteImgShortcut = new QShortcut(QKeySequence::Paste, qDialog);
    pasteImgShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    QObject::connect(pasteImgShortcut, &QShortcut::activated, qDialog, [currentImageValue, imgPathEdit, updateImagePreview]() {
        const QClipboard *clipboard = QGuiApplication::clipboard();
        const QImage img = clipboard->image();
        if (img.isNull()) {
            // Jeśli w schowku jest tekst, wklej go normalnie do aktywnego QLineEdit
            if (auto *focusedEdit = qobject_cast<QLineEdit*>(QApplication::focusWidget())) {
                focusedEdit->paste();
            }
            return;
        }
        QByteArray ba;
        QBuffer buffer(&ba);
        buffer.open(QIODevice::WriteOnly);
        img.save(&buffer, "PNG");

        *currentImageValue = "base64:" + QString::fromLatin1(ba.toBase64());
        imgPathEdit->setText("[Wklejono zdjęcie ze schowka]");
        updateImagePreview();
    });

    imgLayout->addWidget(imgPathEdit, 1);
    imgLayout->addWidget(browseImgBtn);
    imgLayout->addWidget(clearImgBtn);
    layout->addLayout(imgLayout);
    layout->addWidget(imgPreviewLabel);

    // Przełącznik: pytanie otwarte (wpisywanie tekstu) vs zamknięte (wybór)
    const bool initIsOpen = (initialQuestion.getAnswers().size() == 1);
    QCheckBox *openQuestionCb = new QCheckBox("Pytanie otwarte (użytkownik wpisuje odpowiedź)", qDialog);
    openQuestionCb->setChecked(initIsOpen);
    layout->addWidget(openQuestionCb);

    QLabel *openAnsLabel = new QLabel("<b>Poprawna odpowiedź do wpisania:</b>", qDialog);
    QLineEdit *openAnsEdit = new QLineEdit(qDialog);
    openAnsEdit->setPlaceholderText("Wpisz dokładną poprawną odpowiedź...");
    if (initIsOpen) {
        openAnsEdit->setText(initialQuestion.getAnswers().first());
    }
    layout->addWidget(openAnsLabel);
    layout->addWidget(openAnsEdit);

    QLabel *closedAnsLabel = new QLabel("<b>Odpowiedzi (zaznacz poprawne):</b>", qDialog);
    layout->addWidget(closedAnsLabel);

    QScrollArea *scrollArea = new QScrollArea(qDialog);
    scrollArea->setWidgetResizable(true);
    QWidget *scrollWidget = new QWidget(scrollArea);
    QVBoxLayout *answersContainerLayout = new QVBoxLayout(scrollWidget);
    answersContainerLayout->setAlignment(Qt::AlignTop);

    auto answerRows = std::make_shared<QList<AsyncAnswerRow>>();

    auto addAnswerRow = [qDialog, scrollWidget, answersContainerLayout, answerRows](const QString &text = "", bool isCorrect = false) {
        QWidget *rowWidget = new QWidget(scrollWidget);
        QHBoxLayout *rowLayout = new QHBoxLayout(rowWidget);
        rowLayout->setContentsMargins(0, 2, 0, 2);
        rowLayout->setSpacing(6);
#ifdef Q_OS_ANDROID
        QCheckBox *cb = new QCheckBox("OK", rowWidget);
#else
        QCheckBox *cb = new QCheckBox("Poprawna", rowWidget);
#endif
        cb->setChecked(isCorrect);
        QLineEdit *le = new QLineEdit(rowWidget);
        le->setPlaceholderText("Treść odpowiedzi...");
        le->setText(text);
        QPushButton *delBtn = new QPushButton("🗑️", rowWidget);
        delBtn->setMaximumWidth(40);

        rowLayout->addWidget(cb);
        rowLayout->addWidget(le, 1);
        rowLayout->addWidget(delBtn);

        answersContainerLayout->addWidget(rowWidget);

        AsyncAnswerRow ar{cb, le, delBtn};
        answerRows->append(ar);

        QObject::connect(delBtn, &QPushButton::clicked, qDialog, [rowWidget, le, answerRows]() {
            for (int i = 0; i < answerRows->size(); ++i) {
                if ((*answerRows)[i].lineEdit == le) {
                    answerRows->removeAt(i);
                    break;
                }
            }
            rowWidget->deleteLater();
        });
    };

    if (!initialQuestion.getAnswers().isEmpty() && !initIsOpen) {
        const auto ansList = initialQuestion.getAnswers();
        const auto corrList = initialQuestion.getCorrectAnswerIndices();
        for (int i = 0; i < ansList.size(); ++i) {
            addAnswerRow(ansList.at(i), corrList.contains(i));
        }
    } else {
        for (int i = 0; i < 4; ++i) {
            addAnswerRow();
        }
    }

    scrollArea->setWidget(scrollWidget);
    layout->addWidget(scrollArea);

    QPushButton *addAnsBtn = new QPushButton("➕ Dodaj odpowiedź", qDialog);
    layout->addWidget(addAnsBtn);
    QObject::connect(addAnsBtn, &QPushButton::clicked, qDialog, [addAnswerRow]() {
        addAnswerRow();
    });

    auto updateQuestionModeUi = [=](bool isOpen) {
        openAnsLabel->setVisible(isOpen);
        openAnsEdit->setVisible(isOpen);
        closedAnsLabel->setVisible(!isOpen);
        scrollArea->setVisible(!isOpen);
        addAnsBtn->setVisible(!isOpen);
    };
    updateQuestionModeUi(initIsOpen);
    QObject::connect(openQuestionCb, &QCheckBox::toggled, qDialog, updateQuestionModeUi);

    layout->addWidget(new QLabel("<b>Wyjaśnienie (opcjonalnie):</b>", qDialog));
    QLineEdit *expEdit = new QLineEdit(qDialog);
    expEdit->setPlaceholderText("Wyjaśnienie pokazywane po odpowiedzi...");
    expEdit->setText(initialQuestion.getExplanation());
    layout->addWidget(expEdit);

    QHBoxLayout *btnLayout = new QHBoxLayout();
    btnLayout->setSpacing(8);
#ifdef Q_OS_ANDROID
    QPushButton *saveBtn = new QPushButton(isEditing ? "💾 Zapisz" : "💾 Zapisz + następne", qDialog);
    QPushButton *cancelBtn = new QPushButton(isEditing ? "❌ Anuluj" : "❌ Zakończ", qDialog);
#else
    QPushButton *saveBtn = new QPushButton(isEditing ? "💾 Zapisz pytanie" : "💾 Zapisz pytanie i dodaj kolejne", qDialog);
    QPushButton *cancelBtn = new QPushButton(isEditing ? "❌ Anuluj" : "❌ Zakończ tworzenie testu", qDialog);
#endif
    saveBtn->setStyleSheet("background-color: #2b5ddf; color: white; font-weight: bold; padding: 10px; border-radius: 6px;");
    cancelBtn->setStyleSheet("background-color: #dc3545; color: white; font-weight: bold; padding: 10px; border-radius: 6px;");

    btnLayout->addWidget(saveBtn, 1);
    btnLayout->addWidget(cancelBtn, 1);
    layout->addLayout(btnLayout);

    auto savedFlag = std::make_shared<bool>(false);
    auto resultQuestion = std::make_shared<Question>(initialQuestion);

    QObject::connect(saveBtn, &QPushButton::clicked, qDialog, [=]() {
        hideAndroidKeyboard();

        if (qTextEdit->text().trimmed().isEmpty() && currentImageValue->isEmpty()) {
            QMessageBox::warning(qDialog, "Błąd", "Treść pytania lub zdjęcie nie mogą być puste!");
            return;
        }

        QStringList answers;
        QVector<int> correctIndices;

        if (openQuestionCb->isChecked()) {
            const QString openAns = openAnsEdit->text().trimmed();
            if (openAns.isEmpty()) {
                QMessageBox::warning(qDialog, "Błąd", "Wpisz poprawną odpowiedź dla pytania otwartego!");
                return;
            }
            answers.append(openAns);
            correctIndices.append(0);
        } else {
            for (int i = 0; i < answerRows->size(); ++i) {
                QString ansText = (*answerRows)[i].lineEdit->text().trimmed();
                if (!ansText.isEmpty()) {
                    answers.append(ansText);
                    if ((*answerRows)[i].checkBox->isChecked()) {
                        correctIndices.append(answers.size() - 1);
                    }
                }
            }

            if (answers.size() < 2) {
                QMessageBox::warning(qDialog, "Błąd", "Pytanie zamknięte musi mieć co najmniej 2 odpowiedzi!");
                return;
            }
            if (correctIndices.isEmpty()) {
                QMessageBox::warning(qDialog, "Błąd", "Musisz zaznaczyć przynajmniej jedną poprawną odpowiedź!");
                return;
            }
        }

        *resultQuestion = Question(
            qTextEdit->text().trimmed(),
            *currentImageValue,
            answers,
            QVector<QString>(),
            correctIndices,
            expEdit->text().trimmed()
        );
        *savedFlag = true;
        qDialog->accept();
    });

    QObject::connect(cancelBtn, &QPushButton::clicked, qDialog, [qDialog]() {
        hideAndroidKeyboard();
        qDialog->reject();
    });

    QObject::connect(qDialog, &QDialog::finished, qDialog, [savedFlag, resultQuestion, onFinished](int) {
        hideAndroidKeyboard();
        if (onFinished) {
            onFinished(*savedFlag, *resultQuestion);
        }
    });

    qDialog->open();
}

} // namespace

MainWindow::MainWindow(TestManager &manager, QWidget *parent)
    : QMainWindow(parent), m_testManager(manager) {
    setupUi();
    applyStyles();
    updateCategoryFilter();
    refreshTable();
}

MainWindow::~MainWindow() {}

TestManager& MainWindow::getTestManager() {
    return m_testManager;
}

void MainWindow::applyStyles() {
    qApp->setStyle("Fusion");

    QString stylesheet = R"(
        QMainWindow {
            background-color: #f8f9fa;
        }
        QPushButton {
            background-color: #2b5ddf;
            color: white;
            border: none;
            border-radius: 6px;
            padding: 8px 16px;
            font-weight: bold;
            font-size: 13px;
        }
        QPushButton:hover {
            background-color: #1e4bd1;
        }
        QPushButton:pressed {
            background-color: #1538a0;
        }
        QPushButton#editBtn {
            background-color: #0d6efd;
        }
        QPushButton#editBtn:hover {
            background-color: #0b5ed7;
        }
        QPushButton#deleteBtn {
            background-color: #dc3545;
        }
        QPushButton#deleteBtn:hover {
            background-color: #bb2d3b;
        }
        QLineEdit, QComboBox {
            border: 1px solid #ced4da;
            border-radius: 6px;
            padding: 6px 12px;
            background-color: white;
            font-size: 13px;
            selection-background-color: #2b5ddf;
        }
        QLineEdit:focus, QComboBox:focus {
            border: 1px solid #2b5ddf;
        }
        QTableWidget {
            background-color: white;
            border: 1px solid #dee2e6;
            border-radius: 6px;
            gridline-color: #f1f3f5;
            selection-background-color: #e7f0ff;
            selection-color: #212529;
        }
        QHeaderView::section {
            background-color: #e9ecef;
            color: #495057;
            padding: 8px;
            border: none;
            font-weight: bold;
            font-size: 13px;
        }
        QMessageBox {
            background-color: #ffffff;
            color: #212529;
        }
        QMessageBox QLabel {
            color: #212529;
            font-size: 14px;
            font-weight: bold;
        }
        QMessageBox QPushButton {
            background-color: #2b5ddf;
            color: white;
            font-weight: bold;
            padding: 6px 16px;
            border-radius: 6px;
            min-width: 80px;
        }
        QMessageBox QPushButton:hover {
            background-color: #1e4bd1;
        }
    )";

#ifdef Q_OS_ANDROID
    stylesheet += R"(
        QPushButton {
            padding: 10px 8px;
            font-size: 13px;
        }
        QLineEdit, QComboBox {
            padding: 8px 10px;
            font-size: 13px;
        }
        QHeaderView::section {
            padding: 8px 4px;
            font-size: 12px;
        }
    )";
#endif

    this->setStyleSheet(stylesheet);
}

void MainWindow::setupUi() {
    setWindowTitle("Aplikacja Edukacyjna - Quiz / Fiszki");
    resize(860, 540);

    QWidget *centralWidget = new QWidget(this);
    QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);
#ifdef Q_OS_ANDROID
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(10);
#else
    mainLayout->setContentsMargins(20, 20, 20, 20);
    mainLayout->setSpacing(12);
#endif

    // Pasek wyszukiwania + import CSV
    QHBoxLayout *topLayout = new QHBoxLayout();
    topLayout->setSpacing(8);
    m_searchLineEdit = new QLineEdit(this);
#ifdef Q_OS_ANDROID
    m_searchLineEdit->setPlaceholderText("🔍 Szukaj testu...");
#else
    m_searchLineEdit->setPlaceholderText("🔍 Szukaj testu po tytule lub kategorii...");
#endif
    connect(m_searchLineEdit, &QLineEdit::textChanged, this, &MainWindow::onSearchTextChanged);
    topLayout->addWidget(m_searchLineEdit, 1);

#ifdef Q_OS_ANDROID
    m_importCsvButton = new QPushButton("📂 Import CSV", this);
#else
    m_importCsvButton = new QPushButton("📂 Import z Excela (CSV)", this);
#endif
    connect(m_importCsvButton, &QPushButton::clicked, this, &MainWindow::onImportCsvClicked);
    topLayout->addWidget(m_importCsvButton);
    mainLayout->addLayout(topLayout);

    // Pasek filtrowania i sortowania
    m_categoryFilterCombo = new QComboBox(this);
    connect(m_categoryFilterCombo, &QComboBox::currentIndexChanged, this, &MainWindow::onFilterOrSortChanged);

    m_sortCombo = new QComboBox(this);
    m_sortCombo->addItems({"Domyślnie", "Tytuł (A-Z)", "Liczba pytań (malejąco)"});
    connect(m_sortCombo, &QComboBox::currentIndexChanged, this, &MainWindow::onFilterOrSortChanged);

#ifdef Q_OS_ANDROID
    QGridLayout *filterSortLayout = new QGridLayout();
    filterSortLayout->setHorizontalSpacing(8);
    filterSortLayout->setVerticalSpacing(6);
    m_categoryFilterCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_sortCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    filterSortLayout->addWidget(new QLabel("Kategoria:", this), 0, 0);
    filterSortLayout->addWidget(m_categoryFilterCombo, 0, 1);
    filterSortLayout->addWidget(new QLabel("Sortuj:", this), 1, 0);
    filterSortLayout->addWidget(m_sortCombo, 1, 1);
    filterSortLayout->setColumnStretch(1, 1);
    mainLayout->addLayout(filterSortLayout);
#else
    QHBoxLayout *filterSortLayout = new QHBoxLayout();
    filterSortLayout->setSpacing(10);

    filterSortLayout->addWidget(new QLabel("Kategoria:", this));
    m_categoryFilterCombo->setMinimumWidth(160);
    filterSortLayout->addWidget(m_categoryFilterCombo);

    filterSortLayout->addSpacing(15);

    filterSortLayout->addWidget(new QLabel("Sortuj:", this));
    m_sortCombo->setMinimumWidth(190);
    filterSortLayout->addWidget(m_sortCombo);

    filterSortLayout->addStretch();
    mainLayout->addLayout(filterSortLayout);
#endif

    // Tabela testów
    m_tableWidget = new QTableWidget(this);
    m_tableWidget->setColumnCount(3);
    m_tableWidget->setHorizontalHeaderLabels({"Nazwa Testu", "Kategoria", "Liczba Pytań"});
    m_tableWidget->verticalHeader()->setVisible(false);
    m_tableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tableWidget->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);

#ifdef Q_OS_ANDROID
    m_tableWidget->verticalHeader()->setDefaultSectionSize(44);
    m_tableWidget->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tableWidget->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tableWidget->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
#else
    m_tableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
#endif
    mainLayout->addWidget(m_tableWidget);

    // Dolne przyciski akcji
#ifdef Q_OS_ANDROID
    m_addTestButton = new QPushButton("➕ Nowy", this);
    connect(m_addTestButton, &QPushButton::clicked, this, &MainWindow::onAddTestClicked);

    m_editTestButton = new QPushButton("✏️ Edytuj", this);
    m_editTestButton->setObjectName("editBtn");
    connect(m_editTestButton, &QPushButton::clicked, this, &MainWindow::onEditTestClicked);

    m_deleteTestButton = new QPushButton("🗑️ Usuń", this);
    m_deleteTestButton->setObjectName("deleteBtn");
    connect(m_deleteTestButton, &QPushButton::clicked, this, &MainWindow::onDeleteTestClicked);

    m_flashcardButton = new QPushButton("🃏 Fiszki", this);
    connect(m_flashcardButton, &QPushButton::clicked, this, &MainWindow::onStartFlashcardsClicked);

    m_quizButton = new QPushButton("🚀 Rozpocznij Quiz", this);
    connect(m_quizButton, &QPushButton::clicked, this, &MainWindow::onStartQuizClicked);

    QVBoxLayout *bottomContainer = new QVBoxLayout();
    bottomContainer->setSpacing(8);

    QHBoxLayout *crudRow = new QHBoxLayout();
    crudRow->setSpacing(6);
    crudRow->addWidget(m_addTestButton, 1);
    crudRow->addWidget(m_editTestButton, 1);
    crudRow->addWidget(m_deleteTestButton, 1);

    QHBoxLayout *studyRow = new QHBoxLayout();
    studyRow->setSpacing(6);
    studyRow->addWidget(m_flashcardButton, 1);
    studyRow->addWidget(m_quizButton, 1);

    bottomContainer->addLayout(crudRow);
    bottomContainer->addLayout(studyRow);
    mainLayout->addLayout(bottomContainer);
#else
    QHBoxLayout *bottomLayout = new QHBoxLayout();
    bottomLayout->setSpacing(10);

    m_addTestButton = new QPushButton("➕ Nowy Test", this);
    connect(m_addTestButton, &QPushButton::clicked, this, &MainWindow::onAddTestClicked);
    bottomLayout->addWidget(m_addTestButton);

    m_editTestButton = new QPushButton("✏️ Edytuj Test", this);
    m_editTestButton->setObjectName("editBtn");
    connect(m_editTestButton, &QPushButton::clicked, this, &MainWindow::onEditTestClicked);
    bottomLayout->addWidget(m_editTestButton);

    m_deleteTestButton = new QPushButton("🗑️ Usuń Test", this);
    m_deleteTestButton->setObjectName("deleteBtn");
    connect(m_deleteTestButton, &QPushButton::clicked, this, &MainWindow::onDeleteTestClicked);
    bottomLayout->addWidget(m_deleteTestButton);

    bottomLayout->addStretch();

    m_flashcardButton = new QPushButton("🃏 Tryb Fiszki", this);
    connect(m_flashcardButton, &QPushButton::clicked, this, &MainWindow::onStartFlashcardsClicked);
    bottomLayout->addWidget(m_flashcardButton);

    m_quizButton = new QPushButton("🚀 Rozpocznij Quiz", this);
    connect(m_quizButton, &QPushButton::clicked, this, &MainWindow::onStartQuizClicked);
    bottomLayout->addWidget(m_quizButton);

    mainLayout->addLayout(bottomLayout);
#endif

    setCentralWidget(centralWidget);
}

void MainWindow::updateCategoryFilter() {
    const QString previous = m_categoryFilterCombo->currentText();
    m_categoryFilterCombo->blockSignals(true);
    m_categoryFilterCombo->clear();
    m_categoryFilterCombo->addItem("Wszystkie");

    QSet<QString> categories;
    for (const auto &test : m_testManager.getTests()) {
        if (!test.getCategory().trimmed().isEmpty()) {
            categories.insert(test.getCategory().trimmed());
        }
    }

    QStringList sortedCategories = categories.values();
    std::sort(sortedCategories.begin(), sortedCategories.end(), [](const QString &a, const QString &b) {
        return a.localeAwareCompare(b) < 0;
    });
    for (const QString &cat : sortedCategories) {
        m_categoryFilterCombo->addItem(cat);
    }

    int idx = m_categoryFilterCombo->findText(previous);
    m_categoryFilterCombo->setCurrentIndex(idx >= 0 ? idx : 0);
    m_categoryFilterCombo->blockSignals(false);
}

void MainWindow::refreshTable() {
    int sortMode = m_sortCombo->currentIndex();
    if (sortMode == 1) {
        m_testManager.sortByTitle();
    } else if (sortMode == 2) {
        m_testManager.sortByQuestionCount();
    }

    const QString selectedCategory = m_categoryFilterCombo->currentText();
    QList<QuizTest> filtered = m_testManager.filterByCategory(selectedCategory);

    const QString query = m_searchLineEdit->text().trimmed();
    QList<QuizTest> visibleTests;
    if (query.isEmpty()) {
        visibleTests = filtered;
    } else {
        for (const auto &test : filtered) {
            if (test.getTitle().contains(query, Qt::CaseInsensitive) ||
                test.getCategory().contains(query, Qt::CaseInsensitive)) {
                visibleTests.append(test);
            }
        }
    }

    m_tableWidget->setRowCount(visibleTests.size());
    for (int i = 0; i < visibleTests.size(); ++i) {
        const auto &test = visibleTests.at(i);
        auto *titleItem = new QTableWidgetItem(test.getTitle());
        titleItem->setData(Qt::UserRole, test.getTestId());
        m_tableWidget->setItem(i, 0, titleItem);
        m_tableWidget->setItem(i, 1, new QTableWidgetItem(test.getCategory()));
        m_tableWidget->setItem(i, 2, new QTableWidgetItem(QString::number(test.getQuestionCount())));
    }
}

int MainWindow::findSelectedTestIndex() const {
    int row = m_tableWidget->currentRow();
    if (row < 0) return -1;

    QTableWidgetItem *item = m_tableWidget->item(row, 0);
    if (!item) return -1;

    const QString testId = item->data(Qt::UserRole).toString();
    const auto tests = m_testManager.getTests();
    for (int i = 0; i < tests.size(); ++i) {
        if (tests.at(i).getTestId() == testId) {
            return i;
        }
    }
    return -1;
}

void MainWindow::onSearchTextChanged(const QString &) {
    refreshTable();
}

void MainWindow::onFilterOrSortChanged() {
    refreshTable();
}

bool MainWindow::openQuestionEditorDialog(const QString &dialogTitle, Question &question, bool isEditing) {
    hideAndroidKeyboard();

    QEventLoop loop;
    bool saved = false;
    openQuestionEditorAsync(this, dialogTitle, question, isEditing, [&](bool ok, const Question &q) {
        if (ok) {
            question = q;
            saved = true;
        }
        loop.quit();
    });
    loop.exec();
    return saved;
}

void MainWindow::onAddTestClicked() {
    hideAndroidKeyboard();

    QDialog *metaDialog = new QDialog(this);
    metaDialog->setAttribute(Qt::WA_DeleteOnClose);
    metaDialog->setModal(true);
    metaDialog->setWindowTitle("Nowy Test");
#ifdef Q_OS_ANDROID
    metaDialog->resize(this->width() - 24, 240);
#else
    metaDialog->resize(420, 210);
#endif

    QVBoxLayout *layout = new QVBoxLayout(metaDialog);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(10);

    layout->addWidget(new QLabel("<b>Podaj tytuł testu:</b>", metaDialog));
    QLineEdit *titleEdit = new QLineEdit(metaDialog);
    titleEdit->setPlaceholderText("Np. Matematyka - funkcje");
    layout->addWidget(titleEdit);

    layout->addWidget(new QLabel("<b>Podaj kategorię testu:</b>", metaDialog));
    QLineEdit *categoryEdit = new QLineEdit("Ogólne", metaDialog);
    layout->addWidget(categoryEdit);

    QHBoxLayout *btnRow = new QHBoxLayout();
    QPushButton *cancelBtn = new QPushButton("Anuluj", metaDialog);
    cancelBtn->setStyleSheet("background-color: #6c757d; color: white;");
    QPushButton *nextBtn = new QPushButton("Dalej → Pytania", metaDialog);
    btnRow->addWidget(cancelBtn, 1);
    btnRow->addWidget(nextBtn, 1);
    layout->addLayout(btnRow);

    connect(cancelBtn, &QPushButton::clicked, metaDialog, [metaDialog]() {
        hideAndroidKeyboard();
        metaDialog->reject();
    });

    connect(nextBtn, &QPushButton::clicked, metaDialog, [this, metaDialog, titleEdit, categoryEdit]() {
        hideAndroidKeyboard();
        const QString title = titleEdit->text().trimmed();
        if (title.isEmpty()) {
            QMessageBox::warning(metaDialog, "Błąd", "Tytuł testu nie może być pusty!");
            return;
        }
        QString category = categoryEdit->text().trimmed();
        if (category.isEmpty()) {
            category = "Ogólne";
        }

        metaDialog->accept();

        auto newTest = std::make_shared<QuizTest>(
            QString::number(QDateTime::currentMSecsSinceEpoch()),
            title,
            category
        );

        auto askNextQuestion = std::make_shared<std::function<void()>>();
        *askNextQuestion = [this, newTest, title, askNextQuestion]() {
            Question emptyQuestion;
            openQuestionEditorAsync(
                this,
                QString("Kreator Pytania - Test: %1").arg(title),
                emptyQuestion,
                false,
                [this, newTest, title, askNextQuestion](bool saved, const Question &q) {
                    if (saved) {
                        newTest->addQuestion(q);
                        QTimer::singleShot(120, this, [askNextQuestion]() {
                            (*askNextQuestion)();
                        });
                        return;
                    }

                    if (newTest->getQuestions().isEmpty()) {
                        QMessageBox::warning(this, "Informacja", "Nie dodano żadnych pytań, test nie został utworzony.");
                        return;
                    }

                    QString apiError;
                    if (!StorageService::createTestInApi(*newTest, apiError)) {
                        QMessageBox::critical(this, "Błąd zapisu do bazy", apiError);
                        return;
                    }

                    m_testManager.addTest(*newTest);
                    updateCategoryFilter();
                    refreshTable();

                    QMessageBox::information(
                        this,
                        "Sukces",
                        QString("Test '%1' został zapisany w bazie (%2 pytań).")
                            .arg(title)
                            .arg(newTest->getQuestionCount())
                    );
                }
            );
        };

        QTimer::singleShot(120, this, [askNextQuestion]() {
            (*askNextQuestion)();
        });
    });

    metaDialog->open();
}

void MainWindow::onEditTestClicked() {
    int testIdx = findSelectedTestIndex();
    if (testIdx < 0) {
        QMessageBox::warning(this, "Ostrzeżenie", "Zaznacz test w tabeli, który chcesz edytować.");
        return;
    }

    hideAndroidKeyboard();

    auto editedTest = std::make_shared<QuizTest>(m_testManager.getTests().at(testIdx));

    QDialog *editDialog = new QDialog(this);
    editDialog->setAttribute(Qt::WA_DeleteOnClose);
    editDialog->setModal(true);
    editDialog->setWindowTitle(QString("Edycja testu: %1").arg(editedTest->getTitle()));
#ifdef Q_OS_ANDROID
    editDialog->resize(this->size());
    editDialog->setWindowState(Qt::WindowMaximized);
#else
    editDialog->resize(650, 520);
#endif

    QVBoxLayout *layout = new QVBoxLayout(editDialog);
#ifdef Q_OS_ANDROID
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);
#else
    layout->setContentsMargins(20, 20, 20, 20);
    layout->setSpacing(12);
#endif

    layout->addWidget(new QLabel("<b>Nazwa testu:</b>", editDialog));
    QLineEdit *titleEdit = new QLineEdit(editedTest->getTitle(), editDialog);
    layout->addWidget(titleEdit);

    layout->addWidget(new QLabel("<b>Kategoria:</b>", editDialog));
    QLineEdit *categoryEdit = new QLineEdit(editedTest->getCategory(), editDialog);
    layout->addWidget(categoryEdit);

    layout->addWidget(new QLabel("<b>Pytania w teście:</b>", editDialog));
    QListWidget *questionsList = new QListWidget(editDialog);
    layout->addWidget(questionsList);

    auto refreshQuestionsList = [questionsList, editedTest]() {
        questionsList->clear();
        const auto questions = editedTest->getQuestions();
        for (int i = 0; i < questions.size(); ++i) {
            const int ansCount = questions.at(i).getAnswers().size();
            const QString typeTag = (ansCount == 1) ? "otwarte" : QString("%1 odp.").arg(ansCount);
            const QString preview = QString("%1. %2 (%3)")
                                        .arg(i + 1)
                                        .arg(questions.at(i).getQuestionText())
                                        .arg(typeTag);
            questionsList->addItem(preview);
        }
    };
    refreshQuestionsList();

    QHBoxLayout *qBtnLayout = new QHBoxLayout();
    qBtnLayout->setSpacing(6);
#ifdef Q_OS_ANDROID
    QPushButton *addQBtn = new QPushButton("➕ Dodaj", editDialog);
    QPushButton *editQBtn = new QPushButton("✏️ Edytuj", editDialog);
    QPushButton *delQBtn = new QPushButton("🗑️ Usuń", editDialog);
#else
    QPushButton *addQBtn = new QPushButton("➕ Dodaj pytanie", editDialog);
    QPushButton *editQBtn = new QPushButton("✏️ Edytuj pytanie", editDialog);
    QPushButton *delQBtn = new QPushButton("🗑️ Usuń pytanie", editDialog);
#endif
    delQBtn->setObjectName("deleteBtn");
    qBtnLayout->addWidget(addQBtn, 1);
    qBtnLayout->addWidget(editQBtn, 1);
    qBtnLayout->addWidget(delQBtn, 1);
    layout->addLayout(qBtnLayout);

    connect(addQBtn, &QPushButton::clicked, editDialog, [editDialog, editedTest, refreshQuestionsList]() {
        Question q;
        openQuestionEditorAsync(editDialog, "Dodaj nowe pytanie", q, true, [editedTest, refreshQuestionsList](bool saved, const Question &newQ) {
            if (saved) {
                editedTest->addQuestion(newQ);
                refreshQuestionsList();
            }
        });
    });

    connect(editQBtn, &QPushButton::clicked, editDialog, [editDialog, questionsList, editedTest, refreshQuestionsList]() {
        int qRow = questionsList->currentRow();
        if (qRow < 0) {
            QMessageBox::warning(editDialog, "Ostrzeżenie", "Zaznacz pytanie do edycji.");
            return;
        }
        Question q = editedTest->getQuestions().at(qRow);
        openQuestionEditorAsync(editDialog, QString("Edycja pytania #%1").arg(qRow + 1), q, true, [editedTest, qRow, refreshQuestionsList](bool saved, const Question &updatedQ) {
            if (saved) {
                editedTest->updateQuestion(qRow, updatedQ);
                refreshQuestionsList();
            }
        });
    });

    connect(delQBtn, &QPushButton::clicked, editDialog, [editDialog, questionsList, editedTest, refreshQuestionsList]() {
        int qRow = questionsList->currentRow();
        if (qRow < 0) {
            QMessageBox::warning(editDialog, "Ostrzeżenie", "Zaznacz pytanie do usunięcia.");
            return;
        }
        if (editedTest->getQuestionCount() <= 1) {
            QMessageBox::warning(editDialog, "Ostrzeżenie", "Test musi zawierać co najmniej jedno pytanie.");
            return;
        }
        editedTest->removeQuestion(qRow);
        refreshQuestionsList();
    });

    QHBoxLayout *bottomBtns = new QHBoxLayout();
    bottomBtns->setSpacing(8);
#ifdef Q_OS_ANDROID
    QPushButton *saveAllBtn = new QPushButton("💾 Zapisz", editDialog);
    QPushButton *cancelBtn = new QPushButton("Anuluj", editDialog);
    cancelBtn->setStyleSheet("background-color: #6c757d; color: white;");
    bottomBtns->addWidget(cancelBtn, 1);
    bottomBtns->addWidget(saveAllBtn, 1);
#else
    QPushButton *saveAllBtn = new QPushButton("💾 Zapisz zmiany w bazie", editDialog);
    QPushButton *cancelBtn = new QPushButton("Anuluj", editDialog);
    cancelBtn->setStyleSheet("background-color: #6c757d; color: white;");
    bottomBtns->addStretch();
    bottomBtns->addWidget(cancelBtn);
    bottomBtns->addWidget(saveAllBtn);
#endif
    layout->addLayout(bottomBtns);

    connect(cancelBtn, &QPushButton::clicked, editDialog, [editDialog]() {
        hideAndroidKeyboard();
        editDialog->reject();
    });

    connect(saveAllBtn, &QPushButton::clicked, editDialog, [this, editDialog, titleEdit, categoryEdit, editedTest, testIdx]() {
        hideAndroidKeyboard();

        if (titleEdit->text().trimmed().isEmpty()) {
            QMessageBox::warning(editDialog, "Błąd", "Nazwa testu nie może być pusta!");
            return;
        }
        if (editedTest->getQuestions().isEmpty()) {
            QMessageBox::warning(editDialog, "Błąd", "Test musi zawierać co najmniej jedno pytanie!");
            return;
        }

        editedTest->setTitle(titleEdit->text().trimmed());
        editedTest->setCategory(categoryEdit->text().trimmed().isEmpty() ? "Ogólne" : categoryEdit->text().trimmed());

        QString apiError;
        if (!StorageService::updateTestInApi(*editedTest, apiError)) {
            QMessageBox::critical(editDialog, "Błąd zapisu do bazy", apiError);
            return;
        }

        m_testManager.updateTest(testIdx, *editedTest);
        updateCategoryFilter();
        refreshTable();
        QMessageBox::information(editDialog, "Sukces", "Zmiany w teście zostały zapisane w bazie.");
        editDialog->accept();
    });

    editDialog->open();
}

void MainWindow::onDeleteTestClicked() {
    int testIdx = findSelectedTestIndex();
    if (testIdx < 0) {
        QMessageBox::warning(this, "Ostrzeżenie", "Zaznacz test w tabeli, który chcesz usunąć.");
        return;
    }

    auto reply = QMessageBox::question(this, "Potwierdzenie", "Czy na pewno chcesz usunąć zaznaczony test wraz ze wszystkimi pytaniami?", QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (reply == QMessageBox::No) return;

    const QString testId = m_testManager.getTests().at(testIdx).getTestId();
    QString apiError;
    if (!StorageService::deleteTestFromApi(testId, apiError)) {
        QMessageBox::critical(this, "Błąd usuwania z bazy", apiError);
        return;
    }

    m_testManager.removeTest(testIdx);
    updateCategoryFilter();
    refreshTable();
    QMessageBox::information(this, "Sukces", "Test został usunięty z bazy.");
}

void MainWindow::onImportCsvClicked() {
    QString filePath = QFileDialog::getOpenFileName(this, "Wybierz plik CSV z pytaniami", "", "Pliki CSV (*.csv);;Wszystkie pliki (*.*)");
    if (filePath.isEmpty()) return;

    bool ok;
    QString testTitle = QInputDialog::getText(this, "Import testu", "Podaj nazwę dla importowanego testu:", QLineEdit::Normal, "Import z Excela", &ok);
    if (!ok || testTitle.trimmed().isEmpty()) return;

    QuizTest importedTest(QString::number(QDateTime::currentMSecsSinceEpoch()), testTitle.trimmed(), "Import");
    QString errorString;

    if (StorageService::importFromCsv(filePath, importedTest, errorString)) {
        QString apiError;
        if (!StorageService::createTestInApi(importedTest, apiError)) {
            QMessageBox::critical(this, "Błąd zapisu do bazy", apiError);
            return;
        }
        m_testManager.addTest(importedTest);
        updateCategoryFilter();
        refreshTable();
        QMessageBox::information(this, "Sukces", QString("Pomyślnie zaimportowano test do bazy (%1 pytań).").arg(importedTest.getQuestionCount()));
    } else {
        QMessageBox::critical(this, "Błąd importu", errorString);
    }
}

void MainWindow::onStartQuizClicked() {
    int testIdx = findSelectedTestIndex();
    if (testIdx < 0) {
        QMessageBox::warning(this, "Ostrzeżenie", "Wybierz test z tabeli, aby uruchomić tryb quizu.");
        return;
    }

    const auto &tests = m_testManager.getTests();
    const auto &test = tests.at(testIdx);

    if (test.getQuestions().isEmpty()) {
        QMessageBox::warning(this, "Ostrzeżenie", "Ten test nie zawiera żadnych pytań.");
        return;
    }

    // Losowanie kolejności pytań przy każdym starcie quizu
    QList<Question> shuffledQuestions = test.getQuestions();
    std::shuffle(shuffledQuestions.begin(), shuffledQuestions.end(), *QRandomGenerator::global());

    QuizDialog quizDialog(this);
    quizDialog.setWindowTitle(QString("Quiz: %1").arg(test.getTitle()));
#ifdef Q_OS_ANDROID
    quizDialog.resize(this->size());
    quizDialog.setWindowState(Qt::WindowMaximized);
#else
    quizDialog.resize(850, 650);
#endif

    QVBoxLayout *mainLayout = new QVBoxLayout(&quizDialog);
#ifdef Q_OS_ANDROID
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(10);
#else
    mainLayout->setContentsMargins(30, 30, 30, 30);
    mainLayout->setSpacing(15);
#endif
    quizDialog.setStyleSheet("QDialog { background-color: #ffffff; }");

    QLabel *progressLabel = new QLabel(&quizDialog);
    progressLabel->setStyleSheet("color: #6c757d; font-size: 15px; font-weight: bold; qproperty-alignment: AlignCenter;");

#ifdef Q_OS_ANDROID
    QHBoxLayout *headerRow = new QHBoxLayout();
    QPushButton *backBtn = new QPushButton("← Wróć", &quizDialog);
    backBtn->setAutoDefault(false);
    backBtn->setDefault(false);
    backBtn->setStyleSheet("background-color: #6c757d; color: white; font-weight: bold; padding: 6px 12px; border-radius: 6px;");
    QObject::connect(backBtn, &QPushButton::clicked, &quizDialog, &QDialog::reject);
    headerRow->addWidget(backBtn);
    headerRow->addWidget(progressLabel, 1);
    mainLayout->addLayout(headerRow);
#else
    mainLayout->addWidget(progressLabel);
#endif

    QScrollArea *scrollArea = new QScrollArea(&quizDialog);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea->setStyleSheet("QScrollArea { background-color: #ffffff; }");

    QWidget *scrollContent = new QWidget();
    scrollContent->setStyleSheet("background-color: #ffffff;");
    QVBoxLayout *contentLayout = new QVBoxLayout(scrollContent);
    contentLayout->setContentsMargins(0, 4, 0, 4);
#ifdef Q_OS_ANDROID
    contentLayout->setSpacing(10);
#else
    contentLayout->setSpacing(14);
#endif

    QLabel *imageLabel = new QLabel(scrollContent);
    imageLabel->setAlignment(Qt::AlignCenter);
    imageLabel->setVisible(false);
    contentLayout->addWidget(imageLabel);

    QLabel *questionCard = new QLabel(scrollContent);
    questionCard->setWordWrap(true);
    questionCard->setAlignment(Qt::AlignCenter);
    questionCard->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    questionCard->setStyleSheet(
#ifdef Q_OS_ANDROID
        "background-color: #f8f9fa; color: #212529; font-size: 15px; font-weight: bold; "
        "border-radius: 10px; padding: 14px; border: 2px solid #dee2e6;"
#else
        "background-color: #f8f9fa; color: #212529; font-size: 17px; font-weight: bold; "
        "border-radius: 12px; padding: 20px; border: 2px solid #dee2e6;"
#endif
    );
    contentLayout->addWidget(questionCard);

    // Pole tekstowe i feedback dla pytań otwartych
    QLineEdit *openAnswerInput = new QLineEdit(scrollContent);
    openAnswerInput->setPlaceholderText("Wpisz swoją odpowiedź...");
    openAnswerInput->setMinimumHeight(46);
    openAnswerInput->setStyleSheet("QLineEdit { font-size: 15px; padding: 10px; border: 2px solid #ced4da; border-radius: 8px; }");
    openAnswerInput->setVisible(false);
    contentLayout->addWidget(openAnswerInput);

    QLabel *openFeedbackLabel = new QLabel(scrollContent);
    openFeedbackLabel->setWordWrap(true);
    openFeedbackLabel->setAlignment(Qt::AlignCenter);
    openFeedbackLabel->setMinimumHeight(32);
    openFeedbackLabel->setVisible(false);
    contentLayout->addWidget(openFeedbackLabel);

    QGridLayout *tilesLayout = new QGridLayout();
#ifdef Q_OS_ANDROID
    tilesLayout->setSpacing(8);
#else
    tilesLayout->setSpacing(15);
#endif
    contentLayout->addLayout(tilesLayout);
    contentLayout->addStretch(1);

    scrollArea->setWidget(scrollContent);
    mainLayout->addWidget(scrollArea, 1);

    QPushButton *actionButton = new QPushButton("Zatwierdź odpowiedź", &quizDialog);
    actionButton->setAutoDefault(false);
    actionButton->setDefault(false);
    actionButton->setStyleSheet(
        "QPushButton { background-color: #2b5ddf; color: white; font-weight: bold; font-size: 16px; padding: 14px; border-radius: 8px; border: none; }"
        "QPushButton:hover { background-color: #1e4bd1; }"
        "QPushButton:pressed { background-color: #1538a0; }"
    );
    mainLayout->addWidget(actionButton);

    QObject::connect(openAnswerInput, &QLineEdit::returnPressed, actionButton, &QPushButton::click);

    const QString neutralTileStyle =
        "QPushButton {"
        "  background-color: #e9ecef;"
        "  border-radius: 12px;"
        "  padding: 10px 12px;"
        "  border: 2px solid #ced4da;"
        "}"
        "QPushButton:hover {"
        "  background-color: #dee2e6;"
        "  border: 2px solid #adb5bd;"
        "}"
        "QPushButton:checked {"
        "  background-color: #dbe4ff;"
        "  border: 3px solid #2b5ddf;"
        "}"
        "QPushButton QLabel {"
        "  color: #212529;"
        "  font-size: 14px;"
        "  font-weight: bold;"
        "  background: transparent;"
        "  border: none;"
        "}";

    const QString correctTileStyle =
        "QPushButton, QPushButton:checked, QPushButton:disabled {"
        "  background-color: #2e7d32;"
        "  border-radius: 12px;"
        "  padding: 10px 12px;"
        "  border: 3px solid #1b5e20;"
        "}"
        "QPushButton QLabel, QPushButton:disabled QLabel {"
        "  color: #ffffff;"
        "  font-size: 14px;"
        "  font-weight: bold;"
        "  background: transparent;"
        "  border: none;"
        "}";

    const QString wrongTileStyle =
        "QPushButton, QPushButton:checked, QPushButton:disabled {"
        "  background-color: #c62828;"
        "  border-radius: 12px;"
        "  padding: 10px 12px;"
        "  border: 3px solid #8e0000;"
        "}"
        "QPushButton QLabel, QPushButton:disabled QLabel {"
        "  color: #ffffff;"
        "  font-size: 14px;"
        "  font-weight: bold;"
        "  background: transparent;"
        "  border: none;"
        "}";

    int currentQIndex = 0;
    int score = 0;
    bool answerSubmitted = false;
    QList<QPushButton*> answerButtons;
    QList<int> currentMapping;

    auto loadQuestion = [&](int idx) {
        QLayoutItem *item;
        while ((item = tilesLayout->takeAt(0)) != nullptr) {
            delete item->widget();
            delete item;
        }
        answerButtons.clear();
        currentMapping.clear();
        answerSubmitted = false;
        actionButton->setText("Zatwierdź odpowiedź");

        if (idx >= shuffledQuestions.size()) {
            const int total = shuffledQuestions.size();
            const int percent = (total > 0) ? (score * 100) / total : 0;
            QMessageBox resultBox(&quizDialog);
            resultBox.setWindowTitle("Koniec quizu");
            resultBox.setIcon(QMessageBox::Information);
            resultBox.setText(QString("Twój wynik: %1 / %2 (%3%)").arg(score).arg(total).arg(percent));
            resultBox.setStyleSheet(
                "QMessageBox { background-color: #ffffff; }"
                "QMessageBox QLabel { color: #212529; font-size: 16px; font-weight: bold; }"
                "QMessageBox QPushButton { background-color: #2b5ddf; color: #ffffff; font-weight: bold; padding: 6px 18px; border-radius: 6px; }"
            );
            resultBox.exec();
            quizDialog.quizFinished = true;
            quizDialog.accept();
            return;
        }

        const auto &q = shuffledQuestions.at(idx);
        progressLabel->setText(QString("Pytanie %1 z %2").arg(idx + 1).arg(shuffledQuestions.size()));
        questionCard->setText(q.getQuestionText());

        if (!q.getQuestionImagePath().isEmpty()) {
            QPixmap pix = StorageService::loadPixmap(q.getQuestionImagePath());
            if (!pix.isNull()) {
#ifdef Q_OS_ANDROID
                int maxW = qMax(240, this->width() - 32);
                imageLabel->setPixmap(pix.scaled(maxW, 180, Qt::KeepAspectRatio, Qt::SmoothTransformation));
#else
                imageLabel->setPixmap(pix.scaled(450, 180, Qt::KeepAspectRatio, Qt::SmoothTransformation));
#endif
                imageLabel->setVisible(true);
            } else {
                imageLabel->setVisible(false);
            }
        } else {
            imageLabel->setVisible(false);
        }

        const bool isOpenQuestion = (q.getAnswers().size() == 1);
        if (isOpenQuestion) {
            openAnswerInput->clear();
            openAnswerInput->setEnabled(true);
            openAnswerInput->setStyleSheet("QLineEdit { font-size: 15px; padding: 10px; border: 2px solid #ced4da; border-radius: 8px; background: white; color: #212529; }");
            openAnswerInput->setVisible(true);
            openAnswerInput->setFocus();
            openFeedbackLabel->clear();
            openFeedbackLabel->setVisible(false);
            return;
        }

        openAnswerInput->setVisible(false);
        openFeedbackLabel->setVisible(false);

        auto origAnswers = q.getAnswers();
        struct AnsPair {
            QString text;
            int origIdx;
        };
        QVector<AnsPair> pairs;
        for (int i = 0; i < origAnswers.size(); ++i) {
            pairs.append({origAnswers[i], i});
        }

        std::shuffle(pairs.begin(), pairs.end(), *QRandomGenerator::global());

        for (int i = 0; i < pairs.size(); ++i) {
            currentMapping.append(pairs[i].origIdx);

            QPushButton *tileBtn = new QPushButton("", scrollContent);
            tileBtn->setCheckable(true);
            tileBtn->setStyleSheet(neutralTileStyle);
            tileBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);

            QVBoxLayout *btnLayout = new QVBoxLayout(tileBtn);
            btnLayout->setContentsMargins(10, 10, 10, 10);
            QLabel *btnLabel = new QLabel(pairs[i].text, tileBtn);
            btnLabel->setWordWrap(true);
            btnLabel->setAlignment(Qt::AlignCenter);
            btnLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
            btnLayout->addWidget(btnLabel);

#ifdef Q_OS_ANDROID
            tileBtn->setMinimumHeight(54);
            tilesLayout->addWidget(tileBtn, i, 0);
#else
            tileBtn->setMinimumHeight(85);
            int rowPos = i / 2;
            int colPos = i % 2;
            tilesLayout->addWidget(tileBtn, rowPos, colPos);
#endif
            answerButtons.append(tileBtn);
        }
    };

    QObject::connect(actionButton, &QPushButton::clicked, [&]() {
        if (!answerSubmitted) {
            const auto &q = shuffledQuestions.at(currentQIndex);
            const bool isOpenQuestion = (q.getAnswers().size() == 1);

            if (isOpenQuestion) {
                const QString userText = openAnswerInput->text().trimmed();
                if (userText.isEmpty()) {
                    QMessageBox::warning(&quizDialog, "Błąd", "Wpisz odpowiedź przed zatwierdzeniem!");
                    return;
                }
                const QString expectedText = q.getAnswers().first().trimmed();
                const bool isCorrect = (userText.compare(expectedText, Qt::CaseInsensitive) == 0);

                openAnswerInput->setEnabled(false);
                if (isCorrect) {
                    score++;
                    openAnswerInput->setStyleSheet("QLineEdit { font-size: 15px; padding: 10px; border: 3px solid #1b5e20; border-radius: 8px; background: #2e7d32; color: white; font-weight: bold; }");
                    openFeedbackLabel->setText("✔ Poprawna odpowiedź!");
                    openFeedbackLabel->setStyleSheet("color: #2e7d32; font-size: 15px; font-weight: bold;");
                } else {
                    openAnswerInput->setStyleSheet("QLineEdit { font-size: 15px; padding: 10px; border: 3px solid #8e0000; border-radius: 8px; background: #c62828; color: white; font-weight: bold; }");
                    openFeedbackLabel->setText(QString("✖ Błędna odpowiedź. Poprawna: %1").arg(expectedText));
                    openFeedbackLabel->setStyleSheet("color: #c62828; font-size: 15px; font-weight: bold;");
                }
                openFeedbackLabel->setVisible(true);
            } else {
                QVector<int> selectedOriginalIndices;
                for (int i = 0; i < answerButtons.size(); ++i) {
                    if (answerButtons[i]->isChecked()) {
                        selectedOriginalIndices.append(currentMapping[i]);
                    }
                }

                if (selectedOriginalIndices.isEmpty()) {
                    QMessageBox::warning(&quizDialog, "Błąd", "Zaznacz przynajmniej jedną odpowiedź!");
                    return;
                }

                const QVector<int> correctIndices = q.getCorrectAnswerIndices();
                QVector<int> sortedSelected = selectedOriginalIndices;
                QVector<int> sortedCorrect = correctIndices;
                std::sort(sortedSelected.begin(), sortedSelected.end());
                std::sort(sortedCorrect.begin(), sortedCorrect.end());

                if (sortedSelected == sortedCorrect) {
                    score++;
                }

                for (int i = 0; i < answerButtons.size(); ++i) {
                    int origIdx = currentMapping[i];
                    bool isCorrectAnswer = correctIndices.contains(origIdx);
                    bool isSelected = answerButtons[i]->isChecked();

                    answerButtons[i]->setEnabled(false);

                    if (isCorrectAnswer) {
                        answerButtons[i]->setStyleSheet(correctTileStyle);
                    } else if (isSelected) {
                        answerButtons[i]->setStyleSheet(wrongTileStyle);
                    }
                }
            }

            answerSubmitted = true;
            if (currentQIndex + 1 >= shuffledQuestions.size()) {
                actionButton->setText("Zakończ quiz");
            } else {
                actionButton->setText("Następne pytanie");
            }
        } else {
            currentQIndex++;
            loadQuestion(currentQIndex);
        }
    });

    loadQuestion(0);
    quizDialog.exec();
}

void MainWindow::onStartFlashcardsClicked() {
    int testIdx = findSelectedTestIndex();
    if (testIdx < 0) {
        QMessageBox::warning(this, "Ostrzeżenie", "Wybierz test z tabeli, aby uruchomić tryb fiszek.");
        return;
    }

    const auto &tests = m_testManager.getTests();
    const auto &test = tests.at(testIdx);

    if (test.getQuestions().isEmpty()) {
        QMessageBox::warning(this, "Ostrzeżenie", "Ten test nie zawiera żadnych pytań.");
        return;
    }

    QDialog fcDialog(this);
    fcDialog.setWindowTitle(QString("Fiszki: %1").arg(test.getTitle()));
#ifdef Q_OS_ANDROID
    fcDialog.resize(this->size());
    fcDialog.setWindowState(Qt::WindowMaximized);
#else
    fcDialog.resize(500, 450);
#endif
    fcDialog.setStyleSheet("QDialog { background-color: #1e1e2f; }");

    QVBoxLayout layout(&fcDialog);
#ifdef Q_OS_ANDROID
    layout.setContentsMargins(12, 12, 12, 12);
    layout.setSpacing(12);
#else
    layout.setContentsMargins(25, 25, 25, 25);
    layout.setSpacing(15);
#endif

    QLabel progressLabel(&fcDialog);
    progressLabel.setStyleSheet("color: #a0a0c0; font-size: 14px; font-weight: bold; qproperty-alignment: AlignCenter;");

#ifdef Q_OS_ANDROID
    QHBoxLayout *headerRow = new QHBoxLayout();
    QPushButton *backBtn = new QPushButton("← Wróć", &fcDialog);
    backBtn->setStyleSheet("background-color: #3f3f5f; color: white; font-weight: bold; padding: 6px 12px; border-radius: 6px;");
    QObject::connect(backBtn, &QPushButton::clicked, &fcDialog, &QDialog::reject);
    headerRow->addWidget(backBtn);
    headerRow->addWidget(&progressLabel, 1);
    layout.addLayout(headerRow);
#else
    layout.addWidget(&progressLabel);
#endif

    QLabel imageLabel(&fcDialog);
    imageLabel.setAlignment(Qt::AlignCenter);
    imageLabel.setMaximumHeight(160);
    imageLabel.setVisible(false);
    layout.addWidget(&imageLabel);

    QLabel cardLabel(&fcDialog);
    cardLabel.setAlignment(Qt::AlignCenter);
    cardLabel.setWordWrap(true);
    cardLabel.setStyleSheet("font-size: 15px; font-weight: bold; padding: 20px; background-color: #2b2b40; border: 2px solid #3f3f5f; border-radius: 8px; color: #ffffff;");
    layout.addWidget(&cardLabel, 1);

    QPushButton actionButton("Pokaż odpowiedź", &fcDialog);
    actionButton.setStyleSheet("background-color: #2b5ddf; color: white; font-weight: bold; font-size: 15px; padding: 12px; border-radius: 6px;");
    layout.addWidget(&actionButton);

    int index = 0;
    bool showingAnswer = false;

    auto updateCard = [&]() {
        if (index >= test.getQuestions().size()) {
            QMessageBox::information(&fcDialog, "Koniec", "Przejrzano wszystkie fiszki w tym teście!");
            fcDialog.accept();
            return;
        }

        const auto &q = test.getQuestions().at(index);
        progressLabel.setText(QString("Fiszka %1 z %2").arg(index + 1).arg(test.getQuestions().size()));

        if (!q.getQuestionImagePath().isEmpty()) {
            QPixmap pix = StorageService::loadPixmap(q.getQuestionImagePath());
            if (!pix.isNull()) {
#ifdef Q_OS_ANDROID
                int maxW = qMax(240, this->width() - 36);
                imageLabel.setPixmap(pix.scaled(maxW, 150, Qt::KeepAspectRatio, Qt::SmoothTransformation));
#else
                imageLabel.setPixmap(pix.scaled(400, 150, Qt::KeepAspectRatio, Qt::SmoothTransformation));
#endif
                imageLabel.setVisible(true);
            } else {
                imageLabel.setVisible(false);
            }
        } else {
            imageLabel.setVisible(false);
        }

        if (!showingAnswer) {
            cardLabel.setText(QString("[ PYTANIE ]\n\n%1").arg(q.getQuestionText()));
            actionButton.setText("Pokaż odpowiedź");
        } else {
            QString ansText;
            auto correctIndices = q.getCorrectAnswerIndices();
            QStringList correctAnsList;
            for (int idx : correctIndices) {
                if (idx >= 0 && idx < q.getAnswers().size()) {
                    correctAnsList.append(q.getAnswers().at(idx));
                }
            }
            ansText = correctAnsList.isEmpty() ? "Brak odpowiedzi" : correctAnsList.join(", ");

            QString cardContent = QString("[ ODPOWIEDŹ ]\n\n%1").arg(ansText);
            if (!q.getExplanation().isEmpty()) {
                cardContent += QString("\n\nWyjaśnienie: %1").arg(q.getExplanation());
            }
            cardLabel.setText(cardContent);
            actionButton.setText("Następna fiszka");
        }
    };

    QObject::connect(&actionButton, &QPushButton::clicked, [&]() {
        if (!showingAnswer) {
            showingAnswer = true;
        } else {
            showingAnswer = false;
            index++;
        }
        updateCard();
    });

    updateCard();
    fcDialog.exec();
}