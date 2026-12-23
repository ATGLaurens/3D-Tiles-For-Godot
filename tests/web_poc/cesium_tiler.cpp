#include "cesium_tiler.h"

#include <CesiumGeospatial/Ellipsoid.h>
#include <CesiumGeospatial/Cartographic.h>
#include <CesiumGeospatial/GlobeRectangle.h>
#include <CesiumGeospatial/BoundingRegion.h>
#include <glm/vec3.hpp>
#include <glm/mat4x4.hpp>
#include <vector>
#include <cmath>
#include <cstdio>

CesiumTiler::CesiumTiler() {
}

CesiumTiler::~CesiumTiler() {
}

void CesiumTiler::_bind_methods() {
	ClassDB::bind_method(D_METHOD("generate_test_mesh"), &CesiumTiler::generate_test_mesh);
	ClassDB::bind_method(D_METHOD("test_georeference", "latitude", "longitude", "height"), &CesiumTiler::test_georeference);
	ClassDB::bind_method(D_METHOD("set_local_origin", "ecef_x", "ecef_y", "ecef_z"), &CesiumTiler::set_local_origin);
}

void CesiumTiler::generate_test_mesh() {
	CesiumGeospatial::Ellipsoid wgs84 = CesiumGeospatial::Ellipsoid::WGS84;
	
	double longitude = -74.0 * 3.14159265358979 / 180.0;
	double latitude = 40.7 * 3.14159265358979 / 180.0;
	
	double deltaRad = 0.01;
	CesiumGeospatial::GlobeRectangle rectangle{
		longitude - deltaRad,
		longitude + deltaRad,
		latitude - deltaRad,
		latitude + deltaRad
	};
	
	CesiumGeospatial::BoundingRegion region{
		rectangle,
		0.0,
		200.0,
		wgs84
	};
	
	glm::dvec3 center = region.getBoundingBox().getCenter();
	
	const int GRID_SIZE = 8;
	std::vector<glm::vec3> vertices;
	std::vector<uint32_t> indices;
	
	for (int y = 0; y < GRID_SIZE; ++y) {
		for (int x = 0; x < GRID_SIZE; ++x) {
			double lon = rectangle.getWest() + 
						(rectangle.getEast() - rectangle.getWest()) * x / (GRID_SIZE - 1);
			double lat = rectangle.getSouth() + 
						(rectangle.getNorth() - rectangle.getSouth()) * y / (GRID_SIZE - 1);
			double h = 50.0 * std::sin(x * 0.5) * std::cos(y * 0.5);
			
			CesiumGeospatial::Cartographic carto{lon, lat, h};
			glm::dvec3 pos = wgs84.cartographicToCartesian(carto);
			
			glm::vec3 localPos = glm::vec3(pos - center);
			vertices.push_back(localPos);
		}
	}
	
	for (int y = 0; y < GRID_SIZE - 1; ++y) {
		for (int x = 0; x < GRID_SIZE - 1; ++x) {
			int topLeft = y * GRID_SIZE + x;
			int topRight = topLeft + 1;
			int bottomLeft = topLeft + GRID_SIZE;
			int bottomRight = bottomLeft + 1;
			
			indices.push_back(topLeft);
			indices.push_back(bottomLeft);
			indices.push_back(topRight);
			
			indices.push_back(topRight);
			indices.push_back(bottomLeft);
			indices.push_back(bottomRight);
		}
	}
	
	printf("Generated mesh: %zu vertices, %zu indices\n", vertices.size(), indices.size());
	printf("Center (ECEF): %.2f, %.2f, %.2f\n", center.x, center.y, center.z);
}

void CesiumTiler::test_georeference(double latitude, double longitude, double height) {
	CesiumGeospatial::Ellipsoid wgs84 = CesiumGeospatial::Ellipsoid::WGS84;
	
	double latRad = latitude * 3.14159265358979 / 180.0;
	double lonRad = longitude * 3.14159265358979 / 180.0;
	
	CesiumGeospatial::Cartographic carto{lonRad, latRad, height};
	glm::dvec3 ecef = wgs84.cartographicToCartesian(carto);
	
	printf("Lat/Lon/Height: %.4f, %.4f, %.2f\n", latitude, longitude, height);
	printf("ECEF: %.2f, %.2f, %.2f\n", ecef.x, ecef.y, ecef.z);
}

void CesiumTiler::set_local_origin(double ecef_x, double ecef_y, double ecef_z) {
	printf("Local origin set to: %.2f, %.2f, %.2f\n", ecef_x, ecef_y, ecef_z);
}
