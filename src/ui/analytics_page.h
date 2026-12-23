#pragma once

#include <QWidget>

namespace ork::ui {

class AnalyticsPage final : public QWidget {
    Q_OBJECT
public:
    AnalyticsPage(QWidget* parent = nullptr);
};

}
