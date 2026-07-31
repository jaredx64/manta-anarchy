#pragma once

#include <core/types.hpp>
#include <core/math.hpp>

#include <manta/assets.hpp>

#include <types.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct WeaponInfo
{
	Model model;
	Texture textureColor;
	float_v3 positionDefault;
	float_v3 positionAiming;
	float_v3 positionMuzzle;
	float_v3 positionPivot;
	double fovAiming;
	double sensitivityAiming;
	Sound soundFire;
	float fireRateMS;
	float fireDamage;
	bool hasScope;
	bool hideReticle;
};


struct WeaponState
{
	float recoilRoll, recoilRollOffset, recoilRollVelocity;
	float recoilPitch, recoilPitchOffset, recoilPitchVelocity;
	float recoilYaw, recoilYawOffset, recoilYawVelocity;
	float recoilOffset, recoilOffsetOffset, recoilOffsetVelocity;

	float swingYaw, swingPitch;

	float braceYaw, braceYawTo;
	float swayRoll, swayRollTo;


	float transparency;

	float rollBody;
	float pitchBody;
	float yawBody;

	float rollPivot;
	float pitchPivot;
	float yawPivot;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Weapons
{
	extern bool init();
	extern bool free();

	extern void update( Delta delta );

	extern void draw_weapon( Delta delta );
	extern void draw_ui_reticle( Delta delta );

	extern float_r3 weapon_get_barrel_ray_world();
	extern float_r3 weapon_get_ray_reticle_world();

	extern const WeaponInfo &weapon_get_info( WeaponType weaponType );

	extern void fire_weapon();
	extern void fire_weapon_remote( float_v3 position, float_v3 direction, WeaponType weaponType );

	extern void hitmarker_show( float alpha, float scale, Color color );

	extern WeaponState state;
	extern float_v2 reticlePositionScreen;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////