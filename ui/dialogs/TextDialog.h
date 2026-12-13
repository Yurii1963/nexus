#pragma once
#include <QCheckBox>
#include <QDialog>
#include <QFontComboBox>
#include <QPlainTextEdit>
#include <QSpinBox>

#include "core/application/EditorContext.h"

namespace nexus::ui {

class TextDialog : public QDialog {
    Q_OBJECT
public:
    explicit TextDialog(const TextSettings& initial, QWidget* parent = nullptr);
    TextSettings settings() const;
private:
    void updatePreviewFont();
    QPlainTextEdit* edit_;
    QFontComboBox* font_;
    QSpinBox* size_;
    QCheckBox *bold_, *italic_;
};

}  // namespace nexus::ui
