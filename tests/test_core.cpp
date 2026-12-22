// NEXUSWAVE-NODE-IP-MPX - tests of the core.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cstdio>

#include "../core/source_supervisor.hpp"
#include "../core/base/topic.hpp"

static int failures = 0;
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition); \
            ++failures; \
        } \
    } while (false)

int main() {
    nexuswave::SourceSupervisor supervisor(100);
    CHECK(supervisor.active(0) == nexuswave::Source::kNone);
    supervisor.primary_data(0);
    supervisor.backup_data(0);
    CHECK(supervisor.active(100) == nexuswave::Source::kPrimary);
    supervisor.backup_data(150);
    CHECK(supervisor.active(200) == nexuswave::Source::kBackup);
    CHECK(supervisor.active(1000) == nexuswave::Source::kNone);
    CHECK(!nexuswave::topic("mpx-1", "audio.source.status").empty());
    CHECK(nexuswave::topic("ip-mpx-1", "chain") == "nexuswave/ip-mpx-1/chain");
    CHECK(nexuswave::topic("ip+mpx", "chain").empty());
    CHECK(nexuswave::topic("ip-mpx-1", "chain#").empty());
    CHECK(nexuswave::topic("ip-mpx-1", "chain\n").empty());
    std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
