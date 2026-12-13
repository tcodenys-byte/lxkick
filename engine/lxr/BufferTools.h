/*
 * BufferTools.h
 *
 *  Created on: 04.01.2013
 *
 * Copyright (C) 2012-2026 Erica Synths
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * This file is part of the LXR firmware. It is licensed under the GNU General
 * Public License version 3, with the additional permission and terms in
 * NOTICE.md. See LICENSE and NOTICE.md in the root of the repository.
 */

#ifndef BUFFERTOOLS_H_
#define BUFFERTOOLS_H_

/* lxkick port: only the helpers used by the kick voice are kept. The
   packed-SIMD versions (__QADD16 on two samples per word) are written out per
   sample with the same saturating result, so odd block sizes work too. */

#include "lxr_port.h"
#include <string.h>
//---------------------------------------------------
IN_ITCM_RAM static inline void bufferTool_addBuffersSaturating(int16_t* buf1, int16_t* buf2, const uint16_t size)
{
	for(uint16_t i=0;i<size;i++)
	{
		buf1[i] = __QADD16(buf1[i],buf2[i]);
	}
}
//---------------------------------------------------
IN_ITCM_RAM static inline void bufferTool_clearBuffer(int16_t* buf, const uint16_t size)
{
	memset(buf, 0 ,size*sizeof(int16_t));
}
//---------------------------------------------------
static inline void bufferTool_addGain(int16_t* buf, const float gain, const uint16_t size)
{
	uint16_t i;
	for(i=0;i<size;i++)
	{
		buf[i] *= gain;
	}
}
//---------------------------------------------------
static inline void bufferTool_addGainInterpolated(int16_t* buf, const float gain, const float lastGain, const uint16_t size)
{
	uint16_t i;
	for(i=0;i<size;i++)
	{
		/* lxkick: a block of 1 sample (possible when a trigger splits a block)
		   would divide by zero, use the target gain */
		const double frac = size > 1 ? i/(size-1.f) : 1.0;
		const double currentGain = lastGain + frac*(gain - lastGain);
		buf[i] = buf[i] * currentGain;
	}
}
//---------------------------------------------------
#endif /* BUFFERTOOLS_H_ */
