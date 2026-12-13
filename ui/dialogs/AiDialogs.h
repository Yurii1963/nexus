#pragma once
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>

#include "modules/ai/ImageGen.h"

namespace nexus::ui {

/// Генерация картинки по описанию через внешний сервис (нужен интернет и свой ключ API).
class AiGenerateDialog : public QDialog {
    Q_OBJECT
public:
    explicit AiGenerateDialog(QWidget* parent = nullptr);
    QImage result() const { return result_; }
    /// Для тестов: подставить настройки и запустить без клика.
    void startWith(const ai::GenSettings& s, const QString& prompt);
private:
    void onGenerate();
    void onFinished(const QImage& img, const QString& err);
    QPlainTextEdit* prompt_;
    QLineEdit *url_, *model_, *key_;
    QComboBox* size_;
    QCheckBox *transparent_, *remember_;
    QLabel *status_, *preview_;
    QPushButton *go_, *use_;
    ai::ImageGenerator* gen_;
    QImage result_;
};

}  // namespace nexus::ui
