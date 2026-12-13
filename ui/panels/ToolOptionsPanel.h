#pragma once
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QSlider>
#include <QWidget>
#include <functional>

#include "core/application/EditorContext.h"
#include "core/application/Tool.h"

namespace nexus::ui {

/// Панель свойств активного инструмента: показывает только те настройки, которые инструмент использует.
class ToolOptionsPanel : public QWidget {
    Q_OBJECT
public:
    explicit ToolOptionsPanel(EditorContext& ctx, QWidget* parent = nullptr);
    void setTool(Tool* t);
    /// Быстрые клавиши [ ]: изменить размер кисти.
    void bumpSize(int delta);

private:
    struct Row { QLabel* label; QWidget* widget; int flag; };
    QSlider* addSlider(const QString& title, int flag, int min, int max, std::function<int()> get, std::function<void(int)> set,
                       const QString& suffix = QStringLiteral(""));
    void sync();
    void loadCustomTip();

    EditorContext& ctx_;
    QFormLayout* form_;
    QVector<Row> rows_;
    QLabel* title_;
    QComboBox *tip_, *gradKind_, *gradColors_;
    QCheckBox *fill_, *aa_;
    QSlider *size_ = nullptr;
    bool syncing_ = false;
    QVector<std::function<void()>> syncers_;
};

}  // namespace nexus::ui
