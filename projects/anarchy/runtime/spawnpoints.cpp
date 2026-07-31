#include <spawnpoints.hpp>

#include <core/list.hpp>
#include <core/string.hpp>

#include <manta/input.hpp>
#include <manta/window.hpp>
#include <manta/random.hpp>
#include <manta/console.hpp>

#include <model.hpp>
#include <movement.hpp>
#include <camera.hpp>
#include <render.hpp>
#include <player.hpp>
#include <utility.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static List<Spawnpoint> spawnpoints;
static List<Spawnpoint> spawnpointCandidates;

static StaticModel modelSpawnpoint;

static bool DEBUG_SPAWNPOINTS = false;
DVAR( DEBUG_SPAWNPOINTS );

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Spawnpoint spawnpointsObscure[] =
{
	Spawnpoint { .position = float_v3 { 42.649837, 122.829613, 76.002457 }, .yaw = 324.000000f  },
	Spawnpoint { .position = float_v3 { 22.345396, 121.691345, 76.002457 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { -72.296684, 121.262024, 76.002457 }, .yaw = 276.000000f  },
	Spawnpoint { .position = float_v3 { -105.758957, 122.302261, 76.002457 }, .yaw = 324.000000f  },
	Spawnpoint { .position = float_v3 { -105.812103, 70.120514, 76.002457 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { 22.262308, 68.332291, 76.002457 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { 50.773724, 71.235535, 76.002457 }, .yaw = 96.000000f  },
	Spawnpoint { .position = float_v3 { 177.302322, 123.309914, 76.002457 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { 139.669983, 68.667038, 76.002457 }, .yaw = 132.000000f  },
	Spawnpoint { .position = float_v3 { 131.248489, 121.817062, 76.002457 }, .yaw = 276.000000f  },
	Spawnpoint { .position = float_v3 { 138.284790, 83.918282, 12.002455 }, .yaw = 156.000000f  },
	Spawnpoint { .position = float_v3 { 137.648697, 122.989960, 12.002455 }, .yaw = 216.000000f  },
	Spawnpoint { .position = float_v3 { 56.131546, 71.246971, 12.002455 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { 57.131901, 120.757431, 12.002455 }, .yaw = 276.000000f  },
	Spawnpoint { .position = float_v3 { -7.681792, 70.958801, 12.002455 }, .yaw = 96.000000f  },
	Spawnpoint { .position = float_v3 { -8.562907, 117.192474, 12.002455 }, .yaw = 276.000000f  },
	Spawnpoint { .position = float_v3 { -105.818962, 123.905792, 12.002455 }, .yaw = 336.000000f  },
	Spawnpoint { .position = float_v3 { -105.563210, 85.347221, 12.002455 }, .yaw = 36.000000f  },
	Spawnpoint { .position = float_v3 { 155.545761, 19.537428, 12.001094 }, .yaw = 0.000000f  },
	Spawnpoint { .position = float_v3 { 185.921097, -6.050476, 12.001094 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { 185.622726, -86.729897, 12.001094 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 185.108963, -188.580170, 12.001094 }, .yaw = 144.000000f  },
	Spawnpoint { .position = float_v3 { 85.445198, -187.764938, 12.001094 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { 141.228348, -186.818619, 12.001094 }, .yaw = 96.000000f  },
	Spawnpoint { .position = float_v3 { 108.310326, 26.113340, 12.001094 }, .yaw = 252.000000f  },
	Spawnpoint { .position = float_v3 { -43.612705, 26.610809, 12.001094 }, .yaw = 300.000000f  },
	Spawnpoint { .position = float_v3 { -122.995781, -36.335045, 12.001094 }, .yaw = 324.000000f  },
	Spawnpoint { .position = float_v3 { -71.025398, 0.998743, 12.001094 }, .yaw = 324.000000f  },
	Spawnpoint { .position = float_v3 { -37.926525, -187.759964, 12.001093 }, .yaw = 132.000000f  },
	Spawnpoint { .position = float_v3 { -107.490250, -187.404114, 12.001093 }, .yaw = 60.000000f  },
	Spawnpoint { .position = float_v3 { -121.251511, -87.387611, 12.001093 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { -123.055923, -241.618027, 52.002453 }, .yaw = 60.000000f  },
	Spawnpoint { .position = float_v3 { -104.067955, -209.594940, 52.002453 }, .yaw = 276.000000f  },
	Spawnpoint { .position = float_v3 { -37.779209, -209.488724, 52.002453 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { -19.356897, -188.604340, 76.002457 }, .yaw = 312.000000f  },
	Spawnpoint { .position = float_v3 { 66.950066, -189.023605, 76.002457 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { -2.227350, -180.150772, 76.002457 }, .yaw = 324.000000f  },
	Spawnpoint { .position = float_v3 { 43.322880, -172.269180, 76.002457 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { 81.999985, -209.332458, 52.003521 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { 187.216614, -244.167526, 52.002453 }, .yaw = 144.000000f  },
	Spawnpoint { .position = float_v3 { 186.412262, -210.357422, 52.002453 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { 165.054520, -209.145645, 52.000801 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { 114.295296, -243.756119, 52.000801 }, .yaw = 96.000000f  },
	Spawnpoint { .position = float_v3 { -71.176537, -245.999969, 52.002453 }, .yaw = 96.000000f  },
	Spawnpoint { .position = float_v3 { 67.293365, -243.646133, 12.000801 }, .yaw = 144.000000f  },
	Spawnpoint { .position = float_v3 { 67.373596, -189.448792, 12.000801 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { 66.285355, -217.932022, 12.000801 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { -18.939756, -187.788055, 12.000801 }, .yaw = 324.000000f  },
	Spawnpoint { .position = float_v3 { -17.196173, -218.731155, 12.000801 }, .yaw = 0.000000f  },
	Spawnpoint { .position = float_v3 { -15.639004, -242.459244, 12.000801 }, .yaw = 96.000000f  },
};


const Spawnpoint spawnpointsShipment[] =
{
	Spawnpoint { .position = float_v3 { 169.433655, -25.368736, 12.002455 }, .yaw = 132.000000f  },
	Spawnpoint { .position = float_v3 { 170.341217, 68.893463, 12.002455 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { 189.622437, 51.425400, 12.002455 }, .yaw = 324.000000f  },
	Spawnpoint { .position = float_v3 { 244.237610, 51.318859, 12.002454 }, .yaw = 240.000000f  },
	Spawnpoint { .position = float_v3 { 211.013458, 49.501038, 12.002454 }, .yaw = 276.000000f  },
	Spawnpoint { .position = float_v3 { 229.236252, -130.218246, 12.002454 }, .yaw = 96.000000f  },
	Spawnpoint { .position = float_v3 { 207.270615, -111.136772, 12.002454 }, .yaw = 36.000000f  },
	Spawnpoint { .position = float_v3 { 189.522537, -59.474968, 12.002454 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { 189.988449, 12.479063, 12.002454 }, .yaw = 0.000000f  },
	Spawnpoint { .position = float_v3 { 298.535828, -35.157001, 12.002454 }, .yaw = 144.000000f  },
	Spawnpoint { .position = float_v3 { 299.155182, 14.507888, 12.002454 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 241.405182, -58.583817, 12.002454 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 107.659256, -45.743279, 44.002453 }, .yaw = 240.000000f  },
	Spawnpoint { .position = float_v3 { -74.623329, -44.772366, 44.002453 }, .yaw = 324.000000f  },
	Spawnpoint { .position = float_v3 { -74.454338, -98.763054, 44.002453 }, .yaw = 36.000000f  },
	Spawnpoint { .position = float_v3 { 64.570732, -47.347843, 44.002453 }, .yaw = 276.000000f  },
	Spawnpoint { .position = float_v3 { 242.302841, -95.666115, 12.001094 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 107.849426, -97.781670, 44.002453 }, .yaw = 96.000000f  },
	Spawnpoint { .position = float_v3 { 64.364540, -95.355469, 44.002453 }, .yaw = 96.000000f  },
	Spawnpoint { .position = float_v3 { -34.844673, -97.512352, 44.002453 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { -118.805580, -85.999992, 12.002455 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { -202.654266, -82.642586, 12.002455 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { -181.402359, 65.562927, 12.002455 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { -266.023712, 13.381631, 12.002455 }, .yaw = 36.000000f  },
	Spawnpoint { .position = float_v3 { -240.477890, 64.402779, 12.002455 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { -182.503372, 29.875336, 12.002455 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { -203.414886, -24.762562, 12.002455 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { -354.112335, 69.895691, 12.002455 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { -302.366089, 69.854988, 12.002455 }, .yaw = 132.000000f  },
	Spawnpoint { .position = float_v3 { -301.667542, 122.160835, 12.002455 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { -353.476227, 120.595451, 12.002455 }, .yaw = 312.000000f  },
	Spawnpoint { .position = float_v3 { -337.599274, 178.685471, 44.002453 }, .yaw = 0.000000f  },
	Spawnpoint { .position = float_v3 { -295.954712, 216.145279, 44.002453 }, .yaw = 144.000000f  },
	Spawnpoint { .position = float_v3 { -338.553833, 215.965576, 44.002453 }, .yaw = 0.000000f  },
	Spawnpoint { .position = float_v3 { -284.444336, 346.273865, 44.002453 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { -285.907471, 292.664001, 44.002453 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { -337.716309, 294.615265, 44.002453 }, .yaw = 0.000000f  },
	Spawnpoint { .position = float_v3 { -369.462921, 404.248962, 12.002455 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { -325.481995, 418.988434, 12.002455 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { -284.550323, 367.189209, 12.002455 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { -241.647888, 449.929230, 12.002455 }, .yaw = 312.000000f  },
	Spawnpoint { .position = float_v3 { -262.846161, 417.218475, 12.002455 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { -226.332779, 365.999725, 12.002455 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { -188.439163, 449.577972, 12.002455 }, .yaw = 240.000000f  },
	Spawnpoint { .position = float_v3 { -190.362091, 400.919708, 12.002455 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { -123.989876, 421.931244, 44.002453 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { -124.614517, 440.720490, 44.002453 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { -73.538277, 473.628571, 76.002457 }, .yaw = 312.000000f  },
	Spawnpoint { .position = float_v3 { -73.686249, 376.192047, 76.002457 }, .yaw = 0.000000f  },
	Spawnpoint { .position = float_v3 { 106.059181, 474.060181, 76.002457 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { 105.290924, 413.704163, 76.002457 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 105.904930, 375.560425, 76.002457 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { -58.170639, 483.271210, 44.001099 }, .yaw = 324.000000f  },
	Spawnpoint { .position = float_v3 { -57.942589, 366.351257, 12.002455 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { 61.775326, 448.751495, 12.002455 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { 73.873962, 378.167267, 12.002454 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { -7.731950, 259.021729, 12.002454 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { 82.068169, 183.860306, 12.002454 }, .yaw = 108.000000f  },
	Spawnpoint { .position = float_v3 { 50.071461, 217.119110, 12.002454 }, .yaw = 36.000000f  },
	Spawnpoint { .position = float_v3 { 120.413689, 290.199554, 12.002454 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { 170.256546, 283.568665, 12.002454 }, .yaw = 216.000000f  },
	Spawnpoint { .position = float_v3 { 108.341354, 346.120514, 12.002454 }, .yaw = 252.000000f  },
	Spawnpoint { .position = float_v3 { -112.805534, 304.071747, 12.002454 }, .yaw = 24.000000f  },
	Spawnpoint { .position = float_v3 { -159.419373, 299.830872, 12.002454 }, .yaw = 204.000000f  },
	Spawnpoint { .position = float_v3 { -265.456116, 346.300537, 12.002454 }, .yaw = 312.000000f  },
	Spawnpoint { .position = float_v3 { -265.533142, 244.678375, 12.002454 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { -264.748993, 166.737228, 12.002454 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { -158.840103, 166.724548, 12.002454 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { -224.756256, 166.990677, 12.002454 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { -203.009705, 101.841080, 12.002453 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { -137.942291, 37.250443, 12.002453 }, .yaw = 36.000000f  },
	Spawnpoint { .position = float_v3 { -75.243599, -25.207552, 12.002453 }, .yaw = 60.000000f  },
	Spawnpoint { .position = float_v3 { -113.028175, 13.377181, 12.002453 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { -76.293770, 46.035515, 12.001834 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { -22.502712, 38.779076, 12.001834 }, .yaw = 276.000000f  },
	Spawnpoint { .position = float_v3 { 114.572632, -24.758614, 12.001834 }, .yaw = 96.000000f  },
	Spawnpoint { .position = float_v3 { 170.240692, 144.302689, 12.001834 }, .yaw = 144.000000f  },
	Spawnpoint { .position = float_v3 { 168.611984, 215.086319, 12.001834 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 36.606224, 173.670776, 44.002453 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { 10.147558, 237.011246, 44.001884 }, .yaw = 36.000000f  },
	Spawnpoint { .position = float_v3 { 94.321747, 136.575241, 44.306007 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { 26.739132, 159.405029, 44.000916 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { -38.063240, 72.573280, 12.002455 }, .yaw = 96.000000f  },
	Spawnpoint { .position = float_v3 { -134.282379, 175.359039, 12.002455 }, .yaw = 12.000000f  },
	Spawnpoint { .position = float_v3 { -24.018250, 245.691772, 12.002455 }, .yaw = 216.000000f  },
	Spawnpoint { .position = float_v3 { 29.132944, 210.200974, 12.002455 }, .yaw = 204.000000f  },
	Spawnpoint { .position = float_v3 { -1.921386, 182.398758, 12.002455 }, .yaw = 144.000000f  },
	Spawnpoint { .position = float_v3 { -55.370304, 279.243042, 44.002445 }, .yaw = 204.000000f  },
	Spawnpoint { .position = float_v3 { 46.714458, -24.508402, 12.001517 }, .yaw = 96.000000f  },
	Spawnpoint { .position = float_v3 { 72.316109, 150.306671, 12.001093 }, .yaw = 252.000000f  },
	Spawnpoint { .position = float_v3 { 78.234894, 266.752014, 12.002454 }, .yaw = 216.000000f  },
	Spawnpoint { .position = float_v3 { 104.584007, 156.582474, 44.306007 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { 298.473389, 265.299530, 76.001678 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { 236.887512, 264.541840, 76.001678 }, .yaw = 276.000000f  },
	Spawnpoint { .position = float_v3 { 195.529999, 265.493530, 76.001678 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { 195.807358, 86.100479, 76.002457 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { 258.128326, 86.254028, 76.002457 }, .yaw = 96.000000f  },
	Spawnpoint { .position = float_v3 { 258.712189, 17.788494, 12.002455 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { 299.206390, 112.485786, 76.002457 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 297.557953, 235.886093, 76.001091 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 305.111969, 249.560211, 44.002453 }, .yaw = 216.000000f  },
	Spawnpoint { .position = float_v3 { 190.375992, 249.520721, 12.001094 }, .yaw = 312.000000f  },
	Spawnpoint { .position = float_v3 { 273.813782, 140.513306, 12.001094 }, .yaw = 204.000000f  },
	Spawnpoint { .position = float_v3 { 272.921631, 115.868996, 12.001094 }, .yaw = 156.000000f  },
	Spawnpoint { .position = float_v3 { 206.543243, 118.753738, 12.001094 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { 190.561234, 133.656097, 12.001094 }, .yaw = 0.000000f  },
	Spawnpoint { .position = float_v3 { -34.651382, 473.504089, 76.002457 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { 18.056839, -91.301346, 44.002453 }, .yaw = 96.000000f  },
	Spawnpoint { .position = float_v3 { 60.398968, 471.617767, 76.002457 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { -57.847599, 251.656754, 12.002455 }, .yaw = 264.000000f  },
};


const Spawnpoint spawnpointsSunizona[] =
{
	Spawnpoint { .position = float_v3 { 354.221771, -197.713669, 12.001094 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { 353.196472, -268.043793, 12.001094 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 354.549316, -330.854614, 12.001094 }, .yaw = 132.000000f  },
	Spawnpoint { .position = float_v3 { 277.265015, -329.340454, 12.001094 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { 205.897232, -329.455200, 12.001094 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { 205.709854, -260.143616, 12.001094 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { 226.374985, -128.953995, 12.001094 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 226.069748, 15.009415, 12.001094 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 240.480698, 113.818230, 12.001094 }, .yaw = 144.000000f  },
	Spawnpoint { .position = float_v3 { 354.770660, 117.251984, 12.001094 }, .yaw = 132.000000f  },
	Spawnpoint { .position = float_v3 { 276.284546, 118.069153, 12.001094 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { 354.121826, 236.572510, 12.001094 }, .yaw = 204.000000f  },
	Spawnpoint { .position = float_v3 { 353.504059, 172.909592, 12.001094 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 304.541687, 284.232941, 12.001094 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { 260.813843, 329.409851, 12.001094 }, .yaw = 252.000000f  },
	Spawnpoint { .position = float_v3 { 156.288315, 330.372681, 12.001094 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { 153.170471, 273.510162, 12.001094 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { 129.349350, 358.294128, 12.001094 }, .yaw = 252.000000f  },
	Spawnpoint { .position = float_v3 { 79.111336, 355.519470, 12.001094 }, .yaw = 312.000000f  },
	Spawnpoint { .position = float_v3 { 40.970490, 233.277695, 12.001094 }, .yaw = 276.000000f  },
	Spawnpoint { .position = float_v3 { -39.995335, 233.572159, 12.001094 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { -61.123089, 257.696014, 12.001094 }, .yaw = 132.000000f  },
	Spawnpoint { .position = float_v3 { -114.222717, 258.059875, 12.001094 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { -61.464203, 362.514191, 12.001094 }, .yaw = 228.000000f  },
	Spawnpoint { .position = float_v3 { -62.897030, 311.843811, 12.001094 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { -153.105026, 362.320435, 12.001094 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { -243.531082, 361.394653, 12.001094 }, .yaw = 300.000000f  },
	Spawnpoint { .position = float_v3 { -306.788422, 329.949158, 12.001094 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { -337.719025, 329.793945, 12.001094 }, .yaw = 312.000000f  },
	Spawnpoint { .position = float_v3 { -337.748627, 226.646591, 12.001094 }, .yaw = 0.000000f  },
	Spawnpoint { .position = float_v3 { -338.640961, 119.248779, 12.001094 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { -337.147217, 86.686485, 12.001094 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { -237.935547, 85.446793, 12.001094 }, .yaw = 144.000000f  },
	Spawnpoint { .position = float_v3 { -288.943359, 85.882774, 12.001094 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { -238.367767, 123.639885, 12.001094 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { -209.883835, 54.161350, 12.001094 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { -208.935394, -39.390415, 12.001094 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { -250.374557, -53.753681, 12.001094 }, .yaw = 276.000000f  },
	Spawnpoint { .position = float_v3 { -339.194305, -52.811436, 12.001094 }, .yaw = 312.000000f  },
	Spawnpoint { .position = float_v3 { -338.849823, -202.861237, 12.001094 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { -305.300049, -248.585129, 12.001094 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { -305.907318, -329.160461, 12.001094 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { -189.283524, -331.016541, 12.001094 }, .yaw = 132.000000f  },
	Spawnpoint { .position = float_v3 { -254.076889, -329.645569, 12.001094 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { -189.872330, -247.980591, 12.001094 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { -141.298492, -202.164734, 12.001094 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { -24.918869, -202.524536, 12.001094 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { 61.840561, -202.501190, 12.001094 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { 173.584320, -201.408432, 12.001094 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { 53.317280, -98.000671, 12.002121 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { -65.470680, -102.163460, 12.002121 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { -93.965317, -32.713680, 12.002121 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { -92.771309, 78.602074, 12.002121 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { -23.023998, 101.001122, 12.002121 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { 84.385612, 101.694969, 12.002121 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { 110.428276, 12.603797, 12.002121 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { 110.212135, -82.052185, 12.002120 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { 244.581009, 90.969337, 12.001094 }, .yaw = 312.000000f  },
	Spawnpoint { .position = float_v3 { 347.809357, 90.974068, 12.001094 }, .yaw = 240.000000f  },
	Spawnpoint { .position = float_v3 { 346.333099, 8.799697, 12.001094 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 246.352020, 9.334856, 12.001094 }, .yaw = 0.000000f  },
	Spawnpoint { .position = float_v3 { 246.070679, -104.516006, 12.001094 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { 244.286209, -171.081619, 12.001094 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { 314.430389, -170.730225, 12.001094 }, .yaw = 132.000000f  },
	Spawnpoint { .position = float_v3 { 277.734100, -170.081284, 12.001094 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { 346.031830, -68.238640, 12.001094 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 347.735870, -170.446365, 52.002453 }, .yaw = 120.000000f  },
	Spawnpoint { .position = float_v3 { 287.573059, -169.751526, 52.002453 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { 244.749313, -169.925079, 52.002453 }, .yaw = 60.000000f  },
	Spawnpoint { .position = float_v3 { 246.434906, -59.618584, 52.002453 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { 246.022003, 30.173798, 52.002453 }, .yaw = 0.000000f  },
	Spawnpoint { .position = float_v3 { 346.962036, -26.927973, 52.002453 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 244.328308, 91.019333, 52.002453 }, .yaw = 312.000000f  },
	Spawnpoint { .position = float_v3 { 346.265289, 90.663292, 108.002457 }, .yaw = 216.000000f  },
	Spawnpoint { .position = float_v3 { 285.722534, 31.813692, 148.002457 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { 285.301392, 66.097946, 148.002457 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { 354.557556, 21.157669, 148.002457 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 353.845703, -79.813103, 148.002457 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 354.148895, -159.597549, 148.002457 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 153.025040, -330.568634, 204.001099 }, .yaw = 84.000000f  },
	Spawnpoint { .position = float_v3 { 43.307564, -329.651520, 204.001099 }, .yaw = 96.000000f  },
	Spawnpoint { .position = float_v3 { -78.914391, -329.820831, 204.001099 }, .yaw = 96.000000f  },
	Spawnpoint { .position = float_v3 { -178.713165, -329.903381, 204.001099 }, .yaw = 48.000000f  },
	Spawnpoint { .position = float_v3 { -178.544601, -264.747864, 204.001099 }, .yaw = 360.000000f  },
	Spawnpoint { .position = float_v3 { -330.623871, 66.752357, 204.001099 }, .yaw = 312.000000f  },
	Spawnpoint { .position = float_v3 { -243.578873, 66.277718, 204.001099 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { -329.963959, -32.347721, 204.001099 }, .yaw = 0.000000f  },
	Spawnpoint { .position = float_v3 { 26.183273, -250.235870, 204.002457 }, .yaw = 264.000000f  },
	Spawnpoint { .position = float_v3 { 60.863880, -249.846756, 204.002457 }, .yaw = 276.000000f  },
	Spawnpoint { .position = float_v3 { 265.834534, 38.139481, 148.002457 }, .yaw = 180.000000f  },
	Spawnpoint { .position = float_v3 { 145.135757, 254.844955, 12.001094 }, .yaw = 276.000000f  },
};


////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

constexpr usize spawnpointCount[LEVELID_COUNT] =
{
	ARRAY_LENGTH( spawnpointsObscure ), // LevelID_Obscure
	ARRAY_LENGTH( spawnpointsShipment ), // LevelID_Shipment
	ARRAY_LENGTH( spawnpointsSunizona ), // LevelID_Sunizona
};


constexpr const Spawnpoint *const spawnpointArray[] =
{
	spawnpointsObscure, // LevelID_Obscure
	spawnpointsShipment, // LevelID_Shipment
	spawnpointsSunizona, // LevelID_Sunizona
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void spawnpoints_init()
{
	spawnpoints.init();
	spawnpointCandidates.init();
	modelSpawnpoint.init( Model::spawnpoint );
}


void spawnpoints_free()
{
	modelSpawnpoint.free();

	spawnpointCandidates.free();
	spawnpoints.free();
}


void spawnpoints_load_level( LevelID level )
{
	spawnpoints.clear();
	spawnpointCandidates.clear();

	for( usize i = 0; i < spawnpointCount[level]; i++ )
	{
		spawnpoints.add( spawnpointArray[level][i] );
		spawnpointCandidates.add( spawnpointArray[level][i] );
	}
}


void spawnpoints_update( Delta delta )
{
	if( Keyboard::check_pressed( vk_0 ) )
	{
		Spawnpoint spawnpoint;
		spawnpoint.position = playerController.position;
		spawnpoint.yaw = round( camera.yaw / 12.0f ) * 12.0f;
		spawnpoints.add( spawnpoint );
	}

	if( Keyboard::check_pressed( vk_backspace ) )
	{
		usize indexNearest = USIZE_MAX;
		float distanceNearest = FLOAT_MAX;

		for( usize index = 0; index < spawnpoints.count(); index++ )
		{
			const Spawnpoint &spawnpoint = spawnpoints[index];
			const float distance = float_v3_distance_sqr( spawnpoint.position, camera.position );
			if( distance < distanceNearest )
			{
				distanceNearest = distance;
				indexNearest = index;
			}
		}

		if( indexNearest != USIZE_MAX || distanceNearest < 50.0f * 50.0f )
		{
			spawnpoints.remove( indexNearest );
		}
	}

	if( Keyboard::check_pressed( vk_delete ) )
	{
		spawnpoints.clear();
	}

	if( Keyboard::check_pressed( vk_9 ) )
	{
		String clipboard;

		clipboard.append( "Spawnpoint levelSpawns[] =\n{\n" );
		for( const Spawnpoint &spawnpoint : spawnpoints )
		{
			clipboard.append( "\tSpawnpoint { .position = float_v3 { " );
				clipboard.append( spawnpoint.position.x ).append( ", " );
				clipboard.append( spawnpoint.position.y ).append( ", " );
				clipboard.append( spawnpoint.position.z ).append( " }" );
			clipboard.append( ", .yaw = " );
				clipboard.append( spawnpoint.yaw ).append( "f " );
			clipboard.append( " },\n" );
		}
		clipboard.append( "};\n" );

		Window::set_clipboard( clipboard.cstr() );
	}
}


void spawnpoints_draw_debug( Delta delta )
{
	if( !DEBUG_SPAWNPOINTS ) { return; }

	GfxRenderCommand drawSpawnpoints;
	drawSpawnpoints.shader( Shader::sh_forward );
	drawSpawnpoints.depth_function( GfxDepthFunction_LESS );
	Gfx::render_command_execute( drawSpawnpoints, []()
		{
			Gfx::set_matrix_mvp( double_m44_build_identity(), camera.matrixView, camera.matrixPerspective );
			for( const Spawnpoint &spawnpoint : spawnpoints )
			{
				modelSpawnpoint.draw( spawnpoint.position,
					float_v3 { 1.0f, 1.0f, 1.0f }, float_v3 { 0.0f, 0.0f, 0.0f },
					Skin::spawnpoint_spawnpoint );
			}
		} );

	for( const Spawnpoint &spawnpoint : spawnpoints )
	{
		float_v3 direction = float_v3 { 1.0f, 0.0f, 0.0f }.rotate_z( spawnpoint.yaw );

		draw_line_3d( spawnpoint.position, spawnpoint.position + direction * 8.0f, 4, c_blue, c_blue );
	}
}


Spawnpoint spawnpoint_choose_random( NetworkConnectionHandle handle )
{
	static Random random;
	random.seed( Time::seed() );

	for( usize i = 0; i < spawnpointCandidates.count(); i++ )
	{
		spawnpointCandidates.swap( i, static_cast<usize>( random.next_int( spawnpointCandidates.count() - 1 ) ) );
	}

	for( const Spawnpoint &spawnpoint : spawnpointCandidates )
	{
		bool isValidSpawn = true;
		for( const auto &p : Players::states )
		{
			const NetworkConnectionHandle enemyHandle = p.key;
			const PlayerState &enemyState = p.value;
			if( handle == enemyHandle ) { continue; }

			const float_v3 enemyPosition = float_v3
			{
				enemyState.input.position.x,
				enemyState.input.position.y,
				enemyState.input.position.z,
			};

			const float_v3 spawnpointToEnemy = enemyPosition - spawnpoint.position;
			const float distanceToEnemy = float_v3_length( spawnpointToEnemy );

			const float_r3 ray = float_r3
			{
				spawnpoint.position,
				float_v3_normalize( spawnpointToEnemy ),
			};

			float_r3::hit hit;
			level.collision.raycast_partitions( ray, hit );
			if( hit.distance >= distanceToEnemy ) { isValidSpawn = false; break; }
		}

		// Spawnpoint not visible by anyone, choose this one!
		if( isValidSpawn ) { return spawnpoint; }
	}

	// No valid spawnpoints, arbitrarily pick the first one
	return spawnpointCandidates[0];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////