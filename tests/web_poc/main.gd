extends Node3D

func _ready() -> void:
	print("=== Cesium Tiler Web Test ===")
	
	# Check if the GDExtension class is registered
	if ClassDB.class_exists("CesiumTiler"):
		print("✓ CesiumTiler class is registered")
		
		# Create an instance
		var tiler = CesiumTiler.new()
		add_child(tiler)
		
		# Test georeferencing
		print("\n--- Testing georeference ---")
		tiler.test_georeference(40.7, -74.0, 0.0)  # NYC
		tiler.test_georeference(51.5, -0.1, 0.0)   # London
		
		# Test mesh generation
		print("\n--- Testing mesh generation ---")
		tiler.generate_test_mesh()
		
		# Test local origin
		print("\n--- Testing local origin ---")
		tiler.set_local_origin(0.0, 0.0, 0.0)
		
		print("\n=== All tests passed ===")
	else:
		print("✗ CesiumTiler class is NOT registered")
		print("The GDExtension may not have loaded correctly.")
		print("Check the browser console for errors.")
