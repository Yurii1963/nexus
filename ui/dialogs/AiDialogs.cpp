#include "ui/dialogs/AiDialogs.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QSettings>
#include <QVBoxLayout>

namespace nexus::ui {

AiGenerateDialog::AiGenerateDialog(QWidget* parent) : QDialog(parent), gen_(new ai::ImageGenerator(this)) {
    setWindowTitle("Генерация картинки по описанию");
    resize(560, 640);
    auto* lay = new QVBoxLayout(this);
    auto* note = new QLabel(
        "<b>Это внешний онлайн-сервис, не часть программы.</b> Нужен интернет и ваш собственный ключ API. "
        "Запросы обычно платные — стоимость определяет сервис. Описание и ключ отправляются только на указанный адрес (https).");
    note->setWordWrap(true);
    lay->addWidget(note);

    prompt_ = new QPlainTextEdit;
    prompt_->setPlaceholderText("Например: пиксельный рыцарь в синих доспехах, вид сбоку, белый фон");
    prompt_->setFixedHeight(90);
    lay->addWidget(prompt_);

    QSettings s;
    auto* form = new QFormLayout;
    url_ = new QLineEdit(s.value("ai/baseUrl", ai::GenSettings().baseUrl).toString());
    model_ = new QLineEdit(s.value("ai/model", ai::GenSettings().model).toString());
    key_ = new QLineEdit(s.value("ai/key").toString());
    key_->setEchoMode(QLineEdit::Password);
    key_->setPlaceholderText("sk-…");
    size_ = new QComboBox;
    for (int v : {512, 1024}) size_->addItem(QStringLiteral("%1 × %1").arg(v), v);
    size_->setCurrentIndex(1);
    form->addRow("Адрес сервиса (OpenAI-совместимый)", url_);
    form->addRow("Модель", model_);
    form->addRow("Ключ API", key_);
    form->addRow("Размер", size_);
    lay->addLayout(form);
    transparent_ = new QCheckBox("Просить прозрачный фон (не все сервисы умеют)");
    remember_ = new QCheckBox("Запомнить ключ на этом компьютере (хранится в настройках открытым текстом)");
    remember_->setChecked(!s.value("ai/key").toString().isEmpty());
    lay->addWidget(transparent_);
    lay->addWidget(remember_);

    go_ = new QPushButton("Сгенерировать");
    lay->addWidget(go_);
    status_ = new QLabel;
    status_->setWordWrap(true);
    lay->addWidget(status_);
    preview_ = new QLabel;
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setMinimumHeight(220);
    preview_->setStyleSheet("background:#222;border:1px solid #444;");
    lay->addWidget(preview_, 1);

    auto* bb = new QDialogButtonBox;
    use_ = bb->addButton("Добавить слоем", QDialogButtonBox::AcceptRole);
    use_->setEnabled(false);
    bb->addButton("Закрыть", QDialogButtonBox::RejectRole);
    lay->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(go_, &QPushButton::clicked, this, &AiGenerateDialog::onGenerate);
    connect(gen_, &ai::ImageGenerator::finished, this, &AiGenerateDialog::onFinished);
    connect(this, &QDialog::rejected, gen_, &ai::ImageGenerator::cancel);
}

void AiGenerateDialog::onGenerate() {
    ai::GenSettings g;
    g.baseUrl = url_->text();
    g.model = model_->text().trimmed();
    g.apiKey = key_->text();
    g.size = size_->currentData().toInt();
    g.transparent = transparent_->isChecked();
    QSettings s;
    s.setValue("ai/baseUrl", g.baseUrl);
    s.setValue("ai/model", g.model);
    if (remember_->isChecked()) s.setValue("ai/key", g.apiKey); else s.remove("ai/key");
    startWith(g, prompt_->toPlainText());
}

void AiGenerateDialog::startWith(const ai::GenSettings& s, const QString& prompt) {
    go_->setEnabled(false);
    use_->setEnabled(false);
    status_->setText("Отправляю запрос… (обычно 10–60 секунд)");
    gen_->generate(s, prompt);
}

void AiGenerateDialog::onFinished(const QImage& img, const QString& err) {
    go_->setEnabled(true);
    if (!err.isEmpty()) { status_->setText("<span style='color:#f77'>Ошибка: " + err.toHtmlEscaped() + "</span>"); return; }
    result_ = img;
    status_->setText(QStringLiteral("Готово: %1 × %2").arg(img.width()).arg(img.height()));
    preview_->setPixmap(QPixmap::fromImage(img).scaled(preview_->size() - QSize(8, 8), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    use_->setEnabled(true);
}

}  // namespace nexus::ui
