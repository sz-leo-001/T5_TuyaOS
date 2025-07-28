/**
 * @file ai_board.h
 * @brief 
 * @version 0.1
 * @date 2025-03-24
 * 
 * @copyright Copyright (c) 2025 Tuya Inc. All Rights Reserved.
 * 
 * Permission is hereby granted, to any person obtaining a copy of this software and
 * associated documentation files (the "Software"), Under the premise of complying 
 * with the license of the third-party open source software contained in the software,
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software.
 * The above copyright notice and this permission notice shall be included
 * in all copies or substantial portions of the Software.
 * 
 */

#ifndef __AI_BOARD_H__
#define __AI_BOARD_H__

#include "tuya_cloud_types.h"

typedef struct {
    BOOL_T vad;
} AI_BOARD_CFG_T;

OPERATE_RET ai_board_init(AI_BOARD_CFG_T *cfg);

#endif /* __AI_BOARD_H__ */
