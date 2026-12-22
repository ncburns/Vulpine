// SPDX-License-Identifier: GPL-2.0-or-later
// Link the original attack jobs. Leave the synthetic pipe counts used
// by the independent Demoman tests in replay.cpp.
#define CountPipebombs JobPipeCount
#include "../plugin/bot_job_functions.cpp"
