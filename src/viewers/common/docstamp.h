// docstamp.h — «отпечаток» данных документа вьювера.

/// @file docstamp.h
/// @brief Признак изменения данных документа: по нему дополнительные окна узнают, что пора обновиться.
///
/// Часть модуля «Общие средства вьюверов». Подключается там, где известен документ
/// вьювера (`TMCGROUTDoc.h`).
/// @see https://www.tamic.ru/docs/code/viewers-common.html#live
#pragma once

#include <QHashFunctions>

#include <cstring>

#include "curvelabel.h"

/// @brief Вычисляет отпечаток данных всех кривых документа.
/// @tparam Doc  `TMC_GR_DOC` или его вариант в TMC_DN
/// @param[in] doc  графики документа
/// @return Число, которое меняется вместе с данными, подписями, файлами и видимостью кривых; не 0.
template <class Doc>
size_t tmcDocStamp(const Doc &doc)
{
    size_t h = 1 + size_t(tmclabel::g_mode);
    const auto add = [&h](const void *data, size_t bytes) { h = data ? qHashBits(data, bytes, h) : h * 31 + 7; };
    for (int i = 0; i < doc.nGraph && doc.psGraph; ++i) {
        const auto &g = doc.psGraph[i];
        const size_t n = g.nPoint > 0 ? size_t(g.nPoint) : 0;
        add(&g.nPoint, sizeof g.nPoint);
        add(&g.OutFlag, sizeof g.OutFlag);
        add(g.szGrapPodp, g.szGrapPodp ? std::strlen(g.szGrapPodp) : 0);
        add(g.szFileName, g.szFileName ? std::strlen(g.szFileName) : 0);
        if (!n)
            continue;
        add(g.pFreq, n * sizeof(double));
        add(g.pSmatr, n * sizeof(_complex));
        // У выражения над S-параметрами своих значений нет — берутся данные его файлов.
        for (int k = 0; g.pcExpr && !g.pSmatr && k < g.pcExpr->GetNVar(); ++k) {
            const int *count = g.pcExpr->GetNPoint(k);
            _complex **values = g.pcExpr->GetSMatrArray(k);
            if (count && values && *count > 0)
                add(*values, size_t(*count) * sizeof(_complex));
        }
    }
    return h ? h : 1;
}
