// Copyright 2018 Vijayakumar Balakrishnan
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
// http ://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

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
