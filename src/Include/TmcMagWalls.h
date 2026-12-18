/// @file TmcMagWalls.h
/// @brief Стенки MAGNETIC, которые соприкасаются или перекрываются: общий тип узла по всем стенкам (дефект 191).
///
/// Блок MAGNETIC определяет тип своих узлов только по себе. Если рядом стоит вторая стенка, в их общем
/// углу получается узел «грань», одна линия которого уходит внутрь соседней стенки, а там U = 0. Фаза
/// отражения неверна, а при заходе стенок друг за друга расчёт расходится. Здесь закрытые стенками
/// четверти ячейки узла складываются по всем блокам, и тип узла назначается по сумме. Формулы узлов
/// (`RunBlockNode`) прежние: у внутреннего угла это `CTMCRTH_BLCKNTYPE_ABSR_1111_1..4`.
/// @note Подключать после `Tmcgrviw.h` и `TmcRTHNodeDiel.h` ядра (H или X).
#ifndef TMC_MAG_WALLS_H
#define TMC_MAG_WALLS_H

#include <unordered_map>

/// @brief Четверти ячейки узла, закрытые стенкой: 1 — слева снизу, 2 — справа снизу, 4 — справа сверху, 8 — слева сверху.
/// @param[in] nT тип узла `CTMCRTH_BLCKNTYPE_ABSR_*`
/// @return Сумма битов; 15 — узел целиком внутри стенки; 0 — тип не узла стенки.
static inline int TmcWallQuarters( int nT )
{
	switch( nT )
	{
		case CTMCRTH_BLCKNTYPE_ABSR_1001:   return 1;
		case CTMCRTH_BLCKNTYPE_ABSR_1100:   return 2;
		case CTMCRTH_BLCKNTYPE_ABSR_0110:   return 4;
		case CTMCRTH_BLCKNTYPE_ABSR_0011:   return 8;
		case CTMCRTH_BLCKNTYPE_ABSR_1101:   return 1 + 2;
		case CTMCRTH_BLCKNTYPE_ABSR_1110:   return 2 + 4;
		case CTMCRTH_BLCKNTYPE_ABSR_0111:   return 4 + 8;
		case CTMCRTH_BLCKNTYPE_ABSR_1011:   return 1 + 8;
		case CTMCRTH_BLCKNTYPE_ABSR_1111_1: return 1 + 2 + 4;
		case CTMCRTH_BLCKNTYPE_ABSR_1111_2: return 1 + 2 + 8;
		case CTMCRTH_BLCKNTYPE_ABSR_1111_3: return 1 + 4 + 8;
		case CTMCRTH_BLCKNTYPE_ABSR_1111_4: return 2 + 4 + 8;
		case CTMCRTH_BLCKNTYPE_ABSR_0000:
		case CTMCRTH_BLCKNTYPE_ABSR_1111:   return 15;
	};
	return 0;
}

/// @brief Тип узла по сумме закрытых четвертей — обратное к `TmcWallQuarters`.
/// @param[in] nQ сумма битов 0..15
/// @return Тип узла; -1 — типа нет (ничего не закрыто или закрыты две четверти наискосок).
static inline int TmcWallNodeType( int nQ )
{
	switch( nQ )
	{
		case 1:         return CTMCRTH_BLCKNTYPE_ABSR_1001;
		case 2:         return CTMCRTH_BLCKNTYPE_ABSR_1100;
		case 4:         return CTMCRTH_BLCKNTYPE_ABSR_0110;
		case 8:         return CTMCRTH_BLCKNTYPE_ABSR_0011;
		case 1 + 2:     return CTMCRTH_BLCKNTYPE_ABSR_1101;
		case 2 + 4:     return CTMCRTH_BLCKNTYPE_ABSR_1110;
		case 4 + 8:     return CTMCRTH_BLCKNTYPE_ABSR_0111;
		case 1 + 8:     return CTMCRTH_BLCKNTYPE_ABSR_1011;
		case 1 + 2 + 4: return CTMCRTH_BLCKNTYPE_ABSR_1111_1;
		case 1 + 2 + 8: return CTMCRTH_BLCKNTYPE_ABSR_1111_2;
		case 1 + 4 + 8: return CTMCRTH_BLCKNTYPE_ABSR_1111_3;
		case 2 + 4 + 8: return CTMCRTH_BLCKNTYPE_ABSR_1111_4;
		case 15:        return CTMCRTH_BLCKNTYPE_ABSR_0000;
	};
	return -1;
}

/// @brief Назначает общим узлам стенок MAGNETIC тип по всем стенкам сразу (дефект 191).
///
/// Вызывать после построения всех блоков и до расчёта. Если стенка MAGNETIC одна, ничего не меняет.
/// @param[in,out] pcDiel блоки шага
/// @param[in]     nDiel  число блоков
/// @return Сколько узлов блоков получили другой тип.
static inline TmcIdx TmcJoinMagneticWalls( CTmcRTHNodeDiel *pcDiel, int nDiel )
{
	int b, nT, nWall = 0, nQ, nNew;
	TmcIdx i, nNum, nChanged = 0;
	sTmcRTHNodeDielOne *p;
	std::unordered_map<TmcIdx, int> cQuarters;

	if( pcDiel == NULL ) return 0;
	for( b = 0; b < nDiel; b++ )
	{
		pcDiel[b].GpuView( nT, nNum, p );
		if( ( nT == CTMCRTH_BLCKNTYPE_MAGNETIC )&&( p != NULL ) ) nWall++;
	};
	if( nWall < 2 ) return 0;

	for( b = 0; b < nDiel; b++ )
	{
		pcDiel[b].GpuView( nT, nNum, p );
		if( ( nT != CTMCRTH_BLCKNTYPE_MAGNETIC )||( p == NULL ) ) continue;
		for( i = 0; i < nNum; i++ ) cQuarters[ p[i].nNodeGlobal ] |= TmcWallQuarters( p[i].nType );
	};
	for( b = 0; b < nDiel; b++ )
	{
		pcDiel[b].GpuView( nT, nNum, p );
		if( ( nT != CTMCRTH_BLCKNTYPE_MAGNETIC )||( p == NULL ) ) continue;
		for( i = 0; i < nNum; i++ )
		{
			nQ = cQuarters[ p[i].nNodeGlobal ];
			if( nQ == TmcWallQuarters( p[i].nType ) ) continue;
			nNew = TmcWallNodeType( nQ );
			if( nNew < 0 ) continue;		// two quarters on a diagonal: there is no such node, leave as it is
			p[i].nType = nNew;
			nChanged++;
		};
	};
	return nChanged;
}

#endif
