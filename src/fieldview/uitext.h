/// @file uitext.h
/// @brief Текст на языке интерфейса для общих с Qt6-версией файлов fieldfile и fieldtools.
#pragma once

#include "i18n/tmci18n.h"

/// @brief Выбирает русский или английский текст.
inline QString uiText(const char *ru, const char *en) { return tmci18n::tr(ru, en); }
