/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#ifndef SERVICES_MACHINEFACTS_H
#define SERVICES_MACHINEFACTS_H

// THE MACHINE's FACTS for the usage store (USAGE-STATS-1 R2, CALL 8): the OS, the CPU model and threads, the RAM - PRODUCT
// strings and counts, never a host name, user, serial or path (R5). FILE READS (/proc/cpuinfo): run on Qt's global
// pool (the usage service's one future when recording starts), never on the UI thread.

#include "data/usagestore.h"

namespace machinefacts {

usage::Machine read();
/// A product string cut to usage::kProductBytes, never inside a UTF-8 sequence (the GPU's and the VR runtime's too).
std::string cut(std::string s);

}   // namespace machinefacts

#endif // SERVICES_MACHINEFACTS_H
