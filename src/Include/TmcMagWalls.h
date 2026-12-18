/// @file TmcMagWalls.h
/// @brief —тенки MAGNETIC, которые соприкасаютс€ или перекрываютс€: общий тип узла по всем стенкам (дефект 191).
///
/// Ѕлок MAGNETIC определ€ет тип своих узлов только по себе. ≈сли р€дом стоит втора€ стенка, в их общем
/// углу получаетс€ узел Ђграньї, одна лини€ которого уходит внутрь соседней стенки, а там U = 0. ‘аза
/// отражени€ неверна, а при заходе стенок друг за друга расчЄт расходитс€. «десь закрытые стенками
/// четверти €чейки узла складываютс€ по всем блокам, и тип узла назначаетс€ по сумме. ‘ормулы узлов
/// (`RunBlockNode`) прежние: у внутреннего угла это `CTMCRTH_BLCKNTYPE_ABSR_1111_1..4`.
/// @note ѕодключать после `Tmcgrviw.h` и `TmcRTHNodeDiel.h` €дра (H или X).
#ifndef TMC_MAG_WALLS_H
#define TMC_MAG_WALLS_H

#include <unordered_map>

/// @brief „етверти €чейки узла, закрытые стенкой: 1 Ч слева снизу, 2 Ч справа снизу, 4 Ч справа сверху, 8 Ч слева сверху.
/// @param[in] nT тип узла `CTMCRTH_BLCKNTYPE_ABSR_*`
/// @return —умма битов; 15 Ч узел целиком внутри стенки; 0 Ч тип не узла стенки.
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

/// @brief “ип узла по сумме закрытых четвертей Ч обратное к `TmcWallQuarters`.
/// @param[in] nQ сумма битов 0..15
/// @return “ип узла; -1 Ч типа нет (ничего не закрыто или закрыты две четверти наискосок).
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

/// @brief Ќазначает общим узлам стенок MAGNETIC тип по всем стенкам сразу (дефект 191).
///
/// ¬ызывать после построени€ всех блоков и до расчЄта. ≈сли стенка MAGNETIC одна, ничего не мен€ет.
/// @param[in,out] pcDiel блоки шага
/// @param[in]     nDiel  число блоков
/// @return —колько узлов блоков получили другой тип.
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
