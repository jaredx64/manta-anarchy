#include <camera.hpp>

#include <manta/window.hpp>
#include <manta/input.hpp>
#include <manta/console.hpp>
#include <manta/gfx.hpp>

#include <menu.hpp>
#include <chat.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Camera::update( const Delta delta )
{
	forward = double_v3 { 1.0, 0.0, 0.0 };
	const int centerX = Window::width_logical() / 2;
	const int centerY = Window::height_logical() / 2;

	if( Keyboard::check_pressed( vk_m ) ) { mouselook = !mouselook; }
	if( !Window::hasFocus || Console::is_open() || Menu::get_state() != MenuState_None ) { mouselook = false; }

	// Camera
	forward.rotate_y( pitch );
	yaw = wrap( yaw, 0.0, 360.0 );
	forward.rotate_z( yaw );

	// Mouselook
	sensitivity = sensitivityBase * sensitivityZoomFactor;
	Mouse::set_mouselook( !mouselook );
	if( mouselook && !Chat::input_is_active() )
	{
		yawDelta = Mouse::delta_x() * sensitivity * 0.1;
		yaw += yawDelta;
		pitchDelta = Mouse::delta_y() * sensitivity * 0.1;
		pitch += pitchDelta;
		pitch = clamp( pitch, -85.0, 85.0 );
		Mouse::set_position( centerX, centerY );
	}
	else
	{
		yawDelta = 0.0;
		pitchDelta = 0.0;
	}

	// Position
#if 0
	double vStraight = 0.0;
	double vSideways = 0.0;
	double vVertical = 0.0;
	const double speed = ( Keyboard::check( vk_shift ) ? 256.0 : 32.0 ) *
		( Keyboard::check( vk_control ) ? 0.25 : 1.0 );

	if( Keyboard::check( vk_w ) ) { vStraight = +speed; }
	if( Keyboard::check( vk_s ) ) { vStraight = -speed; }
	if( Keyboard::check( vk_d ) ) { vSideways = +speed; }
	if( Keyboard::check( vk_a ) ) { vSideways = -speed; }
	if( Keyboard::check( vk_e ) ) { vVertical = +speed; }
	if( Keyboard::check( vk_q ) ) { vVertical = -speed; }

	velocity *= 0.7;

	velocity.x += lengthdir_x( vSideways, yaw + 90.0 ) +
		lengthdir_x( vStraight, yaw );
	velocity.y += lengthdir_y( vSideways, yaw + 90.0 ) +
		lengthdir_y( vStraight, yaw );
	velocity.z = vVertical;

	x += velocity.x * delta;
	y += velocity.y * delta;
	z += velocity.z * delta;
#endif

	/*
	x += lengthdir_x( vSideways * delta, yaw + 90.0 );
	x += lengthdir_x( vStraight * delta, yaw );
	y += lengthdir_y( vSideways * delta, yaw + 90.0 );
	y += lengthdir_y( vStraight * delta, yaw );
	*/

	// Projection
	fov = fovBase * fovZoomFactor;
	near = 0.1;
	far = 4096.0;
	aspect = Window::width_pixels() / static_cast<float>( Window::height_pixels() );
	matrixView = double_m44_build_lookat( position.x, position.y, position.z,
		position.x + forward.x, position.y + forward.y, position.z + forward.z,
		0.0, 0.0, 1.0 );
	matrixViewLook = double_m44_build_lookat( 0.0, 0.0, 0.0, forward.x, forward.y, forward.z, 0.0, 0.0, 1.0 );
	matrixViewRotation = double_m44_extract_rotation_forward_x( matrixViewLook );
	matrixPerspective = double_m44_build_perspective( fov, aspect, near, far );

	// Frustum
	static bool recalculateFrustum = true;
	if( Keyboard::check_pressed( vk_f ) ) { recalculateFrustum = !recalculateFrustum; }
	if( recalculateFrustum )
	{
		frustum = frustum_build( matrixView, matrixPerspective );
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////