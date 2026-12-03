#pragma once

#include "mathfu.h"

/// Render interpolation: world transform before the last logic step (see KX_KetsjiEngine).
struct KX_InterpTransform {
	mt::vec3 position;
	mt::mat3 orientation;
	mt::vec3 scaling;
};
