// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2018-2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  Marking.cpp
//  SudokuAlgorithm
//

#include <bit>

#include "Marking.h"

namespace SudokuAlgorithm {
	// Count the number of candidates
    UShort Marking::GetCount() const {
        return static_cast<UShort>(std::popcount(candidates_.numbers_));
    }
    
	// Erase the candidates based on the given subset
    bool Marking::Erase(const Marking& subset) {
        UShort n = candidates_.numbers_ & subset.candidates_.numbers_;
        n ^= candidates_.numbers_;
        if (n != 0 && n != candidates_.numbers_) {
            candidates_.numbers_ = n;
			return true;
        }

		return false;
    }
    
	// Return the number if only one candidate is present
    UShort Marking::GetResolvedNumber() const {
        if (!std::has_single_bit(candidates_.numbers_)) {
            return 0;
        }

        return static_cast<UShort>(std::countr_zero(candidates_.numbers_) + 1);
    }
}
