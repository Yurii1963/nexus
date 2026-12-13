#include "ui/dialogs/TextDialog.h"

#include <QDialogButtonBox>
#include <QPushButton>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>

namespace nexus::ui {

TextDialog::TextDialog(const TextSettings& t, QWidget* parent) : QDialog(parent) {
    setWindowTitle("Текст");
    resize(460, 360);
    edit_ = new QPlainTextEdit;
    edit_->setPlainText(t.text);
    edit_->setPlaceholderText("Введите текст (можно несколько строк)");
    font_ = new QFontComboBox;
    font_->setCurrentFont(QFont(t.family));
    size_ = new QSpinBox; size_->setRange(4, 2000); size_->setValue(t.pixelSize); size_->setSuffix(" px");
    bold_ = new QCheckBox("Жирный"); bold_->setChecked(t.bold);
    italic_ = new QCheckBox("Курсив"); italic_->setChecked(t.italic);
    auto* form = new QFormLayout;
    form->addRow("Шрифт", font_);
    form->addRow("Размер", size_);
    auto* h = new QHBoxLayout; h->addWidget(bold_); h->addWidget(italic_); h->addStretch();
    form->addRow(h);
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    bb->button(QDialogButtonBox::Ok)->setText("Вставить");
    bb->button(QDialogButtonBox::Cancel)->setText("Отмена");
    auto* v = new QVBoxLayout(this);
    v->addLayout(form);
    v->addWidget(edit_, 1);
    v->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    for (auto* w : {static_cast<QObject*>(font_), static_cast<QObject*>(size_), static_cast<QObject*>(bold_), static_cast<QObject*>(italic_)}) {
        Q_UNUSED(w);
    }
    connect(font_, &QFontComboBox::currentFontChanged, this, [this] { updatePreviewFont(); });
    connect(size_, &QSpinBox::valueChanged, this, [this] { updatePreviewFont(); });
    connect(bold_, &QCheckBox::toggled, this, [this] { updatePreviewFont(); });
    connect(italic_, &QCheckBox::toggled, this, [this] { updatePreviewFont(); });
    updatePreviewFont();
    edit_->setFocus();
}

void TextDialog::updatePreviewFont() {
    QFont f = font_->currentFont();
    f.setPixelSize(qBound(10, size_->value(), 48));   // предпросмотр в диалоге ограничен, чтобы окно не разрасталось
    f.setBold(bold_->isChecked()); f.setItalic(italic_->isChecked());
    edit_->setFont(f);
}

TextSettings TextDialog::settings() const {
    TextSettings t;
    t.text = edit_->toPlainText();
    t.family = font_->currentFont().family();
    t.pixelSize = size_->value();
    t.bold = bold_->isChecked();
    t.italic = italic_->isChecked();
    return t;
}

}  // namespace nexus::ui
