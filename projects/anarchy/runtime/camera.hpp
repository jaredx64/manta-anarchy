#pragma once

#include <core/math.hpp>

#include <manta/3d.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Camera
{
public:
	void update( const Delta delta );

public:
	double_v3 position = double_v3 { 0.0, 0.0, 0.0 };
	double_v3 forward = double_v3 { 1.0, 0.0, 0.0 };
	double_v3 right = double_v3 { 0.0, 1.0, 0.0 };
	double_v3 up = double_v3 { 0.0, 0.0, 1.0 };

	double_v3 velocity; // TODO: Move to player controller

	double yawDelta = 0.0;
	double pitchDelta = 0.0;
	double yaw = 0.0;
	double pitch = 0.0;
	double fovBase = 90.0;
	double fovZoomFactor = 1.0;
	double fov = 90.0;
	double near = 0.0;
	double far = 1.0;
	double aspect = 1.0;
	double sensitivityBase = 1.0;
	double sensitivityZoomFactor = 1.0;
	double sensitivity = 1.0;

	double_m44 matrixView;
	double_m44 matrixViewLook;
	double_m44 matrixPerspective;
	double_m44 matrixViewRotation;
	FrustumDouble frustum;

	bool mouselook = false;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////