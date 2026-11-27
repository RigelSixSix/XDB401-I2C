/*
 * XDB401 Sensor Library - Host Test
 * Created by Don Gibson, Greybeard Precision Studio
 * Copyright (c) 2026 Don Gibson, Greybeard Precision Studio
 * SPDX-License-Identifier: MIT
 *
 * You're welcome to use, modify, and share this code.
 * When distributing this code or substantial portions of it,
 * including modified versions or code incorporated into another
 * project, please retain this attribution and the licence notice.
 */
#pragma once

// Host tests do not need to wait for a physical conversion.
inline void delay(int) {}
