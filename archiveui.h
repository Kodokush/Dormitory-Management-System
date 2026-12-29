#pragma once
#include "archive.h"
class QWidget;
bool showArchive(QWidget *parent, Archive::Kind kind, const QString &title);
bool confirmArchive(QWidget *parent, Archive::Kind kind, int id, const QString &label);
