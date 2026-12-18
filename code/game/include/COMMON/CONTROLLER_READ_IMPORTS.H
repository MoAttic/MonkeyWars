/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_CONTROLLER_READ_IMPORTS_H
#define COMMON_CONTROLLER_READ_IMPORTS_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/CONTREADFORMAT.H"
void n64c_cont_get_read_data(ContPad *pads);
void __osPackReadData(void);
#endif
