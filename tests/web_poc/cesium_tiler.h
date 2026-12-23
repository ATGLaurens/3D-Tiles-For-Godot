#ifndef CESIUM_TILER_H
#define CESIUM_TILER_H

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/class_db.hpp>

using namespace godot;

class CesiumTiler : public Node3D {
	GDCLASS(CesiumTiler, Node3D)

protected:
	static void _bind_methods();

public:
	CesiumTiler();
	~CesiumTiler();

	// Generate a test mesh from geospatial coordinates
	void generate_test_mesh();

	// Convert lat/lon/height to ECEF coordinates
	void test_georeference(double latitude, double longitude, double height);

	// Get the local origin for Godot precision
	void set_local_origin(double ecef_x, double ecef_y, double ecef_z);
};

#endif // CESIUM_TILER_H
