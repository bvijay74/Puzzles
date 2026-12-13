// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2018-2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  Marking.h
//  SudokuAlgorithm
//

#ifndef Marking_h
#define Marking_h

#include "SudokuAlgorithm.h"

namespace SudokuAlgorithm {
    class Marking final {
    public:
        Marking() : candidates_{0} {
        }

		explicit Marking(UShort n) {
			candidates_.numbers_ = n;
		}

		Marking(const Marking& m) = default;

        ~Marking() = default;

        Marking& operator= (const Marking& m) {
            candidates_.numbers_ = m.candidates_.numbers_;
            return *this;
        }

        [[nodiscard]] bool operator== (const Marking& m) const {
            return candidates_.numbers_ == m.candidates_.numbers_;
        }

        void Mark(UShort num) {
            candidates_.numbers_ |= (1 << (num-1));
        }
        
		void Mark(const Marking& m) {
			candidates_.numbers_ |= m.candidates_.numbers_;
		}

        void Erase(UShort num) {
            candidates_.numbers_ &= ~(1 << (num-1));
        }
        
        void EraseAll() {
            candidates_.numbers_ = 0;
        }
        
        [[nodiscard]] bool IsMarked(UShort num) const {
            return (candidates_.numbers_ & (1 << (num-1))) != 0;
        }

		[[nodiscard]] bool IsEmpty() const {
			return candidates_.numbers_ == 0;
		}

        [[nodiscard]] Marking MatchSubset(const Marking& subset) const {
            return Marking(subset.candidates_.numbers_ & candidates_.numbers_);
        }

		void Intersect(const Marking& m) {
			candidates_.numbers_ &= m.candidates_.numbers_;
		}

		// Count the number of candidates
        [[nodiscard]] UShort GetCount() const;
		// Erase the candidates based on the given subset
        bool Erase(const Marking& subset);
		// Return the number if only one candidate is present
        [[nodiscard]] UShort GetResolvedNumber() const;
        
    private:
        union Candidates {
            struct {
                UShort one_ : 1;
                UShort two_ : 1;
                UShort three_ : 1;
                UShort four_ : 1;
                UShort five_ : 1;
                UShort six_ : 1;
                UShort seven_ : 1;
                UShort eight_ : 1;
                UShort nine_ : 1;
            };
            UShort numbers_;
        } candidates_;
    };
}

#endif /* Marking_h */
