/**
 * Copyright (C) 2026, Ampersand project contributors
 * Copyright (C) 2026, Patrick Perdue, N2DYI
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once

#include <string>

#include "NodeCheck.h"

namespace kc1fsz {
    namespace amp {

/**
 * What the node check looks at: amp-server's settings.
 * @param file The configuration file (empty: the service's, or the one in the home folder)
 * @param inProgram This is the running program (the web page's check), not "amp-server --check"
 */
NodeCheck::Setup nodeCheckSetup(const std::string& file, const char* version, bool inProgram);

    }
}
