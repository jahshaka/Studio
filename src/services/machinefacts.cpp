/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#include "services/machinefacts.h"

#include "irisgl/core/threadbudget.h"

#include <QString>
#include <QSysInfo>

#include <cmath>
#include <fstream>
#include <string>

#if defined(__APPLE__)
#include <sys/sysctl.h>
#endif
#if defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#endif

namespace {

/// A product string cut to kProductBytes, never inside a UTF-8 sequence.
std::string cut(std::string s)
{
    if (s.size() <= usage::kProductBytes) return s;
    std::size_t end = usage::kProductBytes;
    while (end > 0 && (static_cast<unsigned char>(s[end]) & 0xC0) == 0x80) --end;
    s.resize(end);
    return s;
}

std::string cpuModel()
{
#if defined(__linux__)
    std::ifstream cpuinfo("/proc/cpuinfo");
    std::string line;
    while (std::getline(cpuinfo, line)) {
        if (line.rfind("model name", 0) != 0) continue;
        const std::size_t colon = line.find(':');
        if (colon == std::string::npos) return {};
        const std::size_t start = line.find_first_not_of(" \t", colon + 1);
        return start == std::string::npos ? std::string() : line.substr(start);
    }
    return {};
#elif defined(__APPLE__)
    char brand[256] = {};
    std::size_t size = sizeof(brand) - 1;
    if (sysctlbyname("machdep.cpu.brand_string", brand, &size, nullptr, 0) != 0) return {};
    return std::string(brand);
#else
    return {};
#endif
}

int ramGib()
{
#if defined(__unix__) || defined(__APPLE__)
    const long pages = sysconf(_SC_PHYS_PAGES);
    const long pageBytes = sysconf(_SC_PAGE_SIZE);
    if (pages <= 0 || pageBytes <= 0) return 0;
    return int(std::lround(double(pages) * double(pageBytes) / (1024.0 * 1024.0 * 1024.0)));
#else
    return 0;
#endif
}

}   // namespace

namespace machinefacts {

usage::Machine read()
{
    usage::Machine m;
    m.os = cut((QSysInfo::prettyProductName() + QStringLiteral(" / kernel ") + QSysInfo::kernelVersion()).toStdString());
    m.cpu = cut(cpuModel());
    m.cpuThreads = iris::threadBudget().hardware;
    m.ramGib = ramGib();
    return m;
}

}   // namespace machinefacts
