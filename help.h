#pragma once
#include "access.h"
#include "tablepage.h"
#include <functional>
class QPushButton;
QPushButton *helpButton(QWidget *parent, Access::Role role, bool demo, std::function<Section()> current);
