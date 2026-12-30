/// @file stdmfc.h
/// @brief Первый заголовок общих файлов вьюверов: MFC без макросов min и max (они мешают std::min).
#pragma once
#include "stdafx.h"
#undef min
#undef max
