// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
//
// pesticide_types.h
//
// Small shared enums/structs describing how pesticide products are keyed by
// (pesticide type, crop-for-pesticide type). Extracted from Farm.h so that
// Landscape.h can also refer to PesticideKey (for the precomputed candidate
// table) without a circular Farm.h <-> Landscape.h include.
//

#ifndef PESTICIDE_TYPES_H
#define PESTICIDE_TYPES_H

enum class CropTypeForPesticideApplication {
	AreaOutsideTheGrowingSeason,
	OtherSeeds,
	Potatoes,
	WinterRapes,
	WinterCereals,
	SpringRapes,
	SpringCereals,
	Maize,
	Beets,
	Peas,
	GrassAndClover,
	Vegetables,
	FruitsAndOrchards,
	FlowersAndGardens,
	Other
};

enum PesticideType {
	Insecticide,
	Herbicide,
	Fungicide,
	Molluscicide,
	GrowthRegulator,
	SeedCoating
};

struct PesticideKey {
	PesticideType type;
	CropTypeForPesticideApplication crop;
	bool organic;

	bool operator<(const PesticideKey& other) const {
		if (type != other.type) return type < other.type;
		if (crop != other.crop) return crop < other.crop;
		return organic < other.organic;
	}
};

#endif // PESTICIDE_TYPES_H
