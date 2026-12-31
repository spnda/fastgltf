#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/benchmark/catch_benchmark.hpp>

#include <fastgltf/core.hpp>
#include <variant>
#include "fastgltf/types.hpp"
#include "gltf_path.hpp"

// Tests for extension functionality, declared in the same order as the fastgltf::Extensions enum.
// Some tests might need expanding, by being tested on multiple assets.

TEST_CASE("Extension KHR_texture_transform", "[gltf-loader]") {
	auto transformTest = sampleAssets / "Models" / "TextureTransformMultiTest" / "glTF";
	fastgltf::GltfFileStream jsonData(transformTest / "TextureTransformMultiTest.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_texture_transform);
	auto asset = parser.loadGltfJson(jsonData, transformTest, fastgltf::Options::None, fastgltf::Category::Materials);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(!asset->materials.empty());

	auto& material = asset->materials.front();
	REQUIRE(material.pbrData.baseColorTexture.has_value());
	REQUIRE(material.pbrData.baseColorTexture->transform.has_value());
	REQUIRE(material.pbrData.baseColorTexture->transform->uvOffset[0] == 0.705f);
	REQUIRE(material.pbrData.baseColorTexture->transform->rotation == Catch::Approx(1.5707963705062866f));
}

TEST_CASE("Extension KHR_texture_basisu", "[gltf-loader]") {
	auto stainedLamp = sampleAssets / "Models" / "StainedGlassLamp" / "glTF-KTX-BasisU";
	fastgltf::GltfFileStream jsonData(stainedLamp / "StainedGlassLamp.gltf");
	REQUIRE(jsonData.isOpen());

	SECTION("Loading KHR_texture_basisu") {
		fastgltf::Parser parser(fastgltf::Extensions::KHR_texture_basisu);
		auto asset = parser.loadGltfJson(jsonData, path, fastgltf::Options::None,
									 fastgltf::Category::Textures | fastgltf::Category::Images);
		REQUIRE(asset.error() == fastgltf::Error::None);
		REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

		REQUIRE(asset->textures.size() == 19);
		REQUIRE(!asset->images.empty());

		auto& texture = asset->textures[1];
		REQUIRE(!texture.imageIndex.has_value());
		REQUIRE(texture.samplerIndex == 0U);
		REQUIRE(texture.basisuImageIndex.has_value());
		REQUIRE(texture.basisuImageIndex.value() == 1);

		auto& image = asset->images.front();
		auto* filePath = std::get_if<fastgltf::sources::URI>(&image.data);
		REQUIRE(filePath != nullptr);
		REQUIRE(filePath->uri->valid());
		REQUIRE(filePath->uri->isLocalPath());
		REQUIRE(filePath->mimeType == fastgltf::MimeType::KTX2);
	}

	SECTION("Testing requiredExtensions") {
		// We specify no extensions, yet the StainedGlassLamp requires KHR_texture_basisu.
		fastgltf::Parser parser(fastgltf::Extensions::None);
		auto stainedGlassLamp = parser.loadGltfJson(jsonData, path);
		REQUIRE(stainedGlassLamp.error() == fastgltf::Error::MissingExtensions);
	}
}

// TODO: Add tests for MSFT_texture_dds, KHR_mesh_quantization extension

TEST_CASE("Extension KHR_meshopt_compression", "[gltf-loader]") {
	auto brainStem = sampleAssets / "Models" / "BrainStem" / "glTF-Meshopt";
	fastgltf::GltfFileStream jsonData(brainStem / "BrainStem.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_meshopt_compression | fastgltf::Extensions::KHR_mesh_quantization);
	auto asset = parser.loadGltfJson(jsonData, brainStem, fastgltf::Options::None);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	for (auto i = 0; i < 8; ++i) {
		REQUIRE(bool(asset->bufferViews[i].meshoptCompression));
	}

	{
		auto& mc = *asset->bufferViews[0].meshoptCompression;
		REQUIRE(mc.bufferIndex == 0);
		REQUIRE(mc.byteOffset == 0);
		REQUIRE(mc.byteLength == 686);
		REQUIRE(mc.byteStride == 4);
		REQUIRE(mc.mode == fastgltf::MeshoptCompressionMode::Attributes);
		REQUIRE(mc.count == 34084);
	}
	{
		auto& mc = *asset->bufferViews[1].meshoptCompression;
		REQUIRE(mc.bufferIndex == 0);
		REQUIRE(mc.byteOffset == 688);
		REQUIRE(mc.byteLength == 67060);
		REQUIRE(mc.byteStride == 4);
		REQUIRE(mc.mode == fastgltf::MeshoptCompressionMode::Attributes);
		REQUIRE(mc.filter == fastgltf::MeshoptCompressionFilter::Octahedral);
		REQUIRE(mc.count == 34084);
	}
	{
		auto& mc = *asset->bufferViews[2].meshoptCompression;
		REQUIRE(mc.bufferIndex == 0);
		REQUIRE(mc.byteOffset == 67748);
		REQUIRE(mc.byteLength == 138908);
		REQUIRE(mc.byteStride == 12);
		REQUIRE(mc.mode == fastgltf::MeshoptCompressionMode::Attributes);
		REQUIRE(mc.filter == fastgltf::MeshoptCompressionFilter::Exponential);
		REQUIRE(mc.count == 34084);
	}
}

TEST_CASE("Extension KHR_draco_mesh_compression", "[gltf-loader]") {
	auto brainStem = sampleAssets / "Models" / "BrainStem" / "glTF-Draco";
	fastgltf::GltfFileStream jsonData(brainStem / "BrainStem.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_draco_mesh_compression);
	auto asset = parser.loadGltfJson(jsonData, brainStem, fastgltf::Options::None);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(!asset->meshes.empty());
	REQUIRE(asset->meshes[0].primitives.size() >= 2);

	{
		auto& draco = asset->meshes[0].primitives[0].dracoCompression;
		REQUIRE(draco);
		REQUIRE(draco->bufferView == 4);

		REQUIRE(draco->attributes[0].name == "JOINTS_0");
		REQUIRE(draco->attributes[0].accessorIndex == 0);

		REQUIRE(draco->attributes[1].name == "NORMAL");
		REQUIRE(draco->attributes[1].accessorIndex == 1);

		REQUIRE(draco->attributes[2].name == "POSITION");
		REQUIRE(draco->attributes[2].accessorIndex == 2);

		REQUIRE(draco->attributes[3].name == "WEIGHTS_0");
		REQUIRE(draco->attributes[3].accessorIndex == 3);
	}
	{
		auto& draco = asset->meshes[0].primitives[1].dracoCompression;
		REQUIRE(draco);
		REQUIRE(draco->bufferView == 5);

		REQUIRE(draco->attributes[0].name == "JOINTS_0");
		REQUIRE(draco->attributes[0].accessorIndex == 0);

		REQUIRE(draco->attributes[1].name == "NORMAL");
		REQUIRE(draco->attributes[1].accessorIndex == 1);

		REQUIRE(draco->attributes[2].name == "POSITION");
		REQUIRE(draco->attributes[2].accessorIndex == 2);

		REQUIRE(draco->attributes[3].name == "WEIGHTS_0");
		REQUIRE(draco->attributes[3].accessorIndex == 3);
	}
}

TEST_CASE("Extension KHR_lights_punctual", "[gltf-loader]") {
	SECTION("Point light") {
		auto lightsLamp = sampleAssets / "Models" / "LightsPunctualLamp" / "glTF";
		fastgltf::GltfFileStream jsonData(lightsLamp / "LightsPunctualLamp.gltf");
		REQUIRE(jsonData.isOpen());

		fastgltf::Parser parser(fastgltf::Extensions::KHR_lights_punctual);
		auto asset = parser.loadGltfJson(jsonData, lightsLamp, fastgltf::Options::None, fastgltf::Category::Nodes);
		REQUIRE(asset.error() == fastgltf::Error::None);
		REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

		REQUIRE(asset->lights.size() == 5);
		REQUIRE(asset->nodes.size() > 4);

		auto& nodes = asset->nodes;
		REQUIRE(nodes[3].lightIndex.has_value());
		REQUIRE(nodes[3].lightIndex.value() == 0);

		auto& lights = asset->lights;
		REQUIRE(lights[0].name == "Point");
		REQUIRE(lights[0].type == fastgltf::LightType::Point);
		REQUIRE(lights[0].intensity == 15.0f);
		REQUIRE(lights[0].color[0] == Catch::Approx(1.0f));
		REQUIRE(lights[0].color[1] == Catch::Approx(0.63187497854232788f));
		REQUIRE(lights[0].color[2] == Catch::Approx(0.23909975588321689f));
	}

	SECTION("Directional light") {
		auto directionalLight = sampleAssets / "Models" / "DirectionalLight" / "glTF";
		fastgltf::GltfFileStream jsonData(directionalLight / "DirectionalLight.gltf");
		REQUIRE(jsonData.isOpen());

		fastgltf::Parser parser(fastgltf::Extensions::KHR_lights_punctual);
		auto asset = parser.loadGltfJson(jsonData, directionalLight, fastgltf::Options::None, fastgltf::Category::Nodes);
		REQUIRE(asset.error() == fastgltf::Error::None);
		REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

		REQUIRE(asset->lights.size() == 1);

		auto& light = asset->lights.front();
		REQUIRE(light.color == fastgltf::math::nvec3(0.9, 0.8, 0.1));
		REQUIRE(light.intensity == 1.0f);
		REQUIRE(light.type == fastgltf::LightType::Directional);
		REQUIRE(light.name == "Sun");
	}
}

TEST_CASE("KHR_lights_punctual: node with matrix and no light extension", "[gltf-loader]") {
	constexpr std::string_view json = R"({
		"asset":{"version":"2.0"},
		"nodes":[{"matrix":[1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1], "extensions":{}}],
		"scenes":[{"nodes":[0]}],
		"scene":0
	})";

	auto data = fastgltf::GltfDataString(json);
	auto asset = fastgltf::Parser(fastgltf::Extensions::KHR_lights_punctual)
		.loadGltfJson(data, {});
	REQUIRE(asset.has_value());

	REQUIRE(asset->nodes.size() == 1);
	auto& node = asset->nodes[0];
	REQUIRE(std::holds_alternative<fastgltf::math::nmat4x4>(node.transform));
	CHECK(std::get<fastgltf::math::nmat4x4>(node.transform) ==
		fastgltf::math::nmat4x4(1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1));

	CHECK(!node.lightIndex.has_value());

	REQUIRE(asset->defaultScene.has_value());
	CHECK(asset->defaultScene.value() == 0);
}

// TODO: Add tests for EXT_texture_webp extension

TEST_CASE("Extension EXT_lights_image_based", "[gltf-loader]") {
	static constexpr std::string_view json = R"({
		"asset": {"version": "2.0"},
		"extensionsUsed": ["EXT_lights_image_based"],
		"images": [
			{"uri": "0.png"}, {"uri": "1.png"}, {"uri": "2.png"}, {"uri": "3.png"}, {"uri": "4.png"}, {"uri": "5.png"},
			{"uri": "6.png"}, {"uri": "7.png"}, {"uri": "8.png"}, {"uri": "9.png"}, {"uri": "10.png"}, {"uri": "11.png"}
		],
		"extensions": {"EXT_lights_image_based": {"lights": [{
			"name": "Studio",
			"intensity": 2.5,
			"rotation": [0, 0.7071068, 0, 0.7071068],
			"specularImageSize": 256,
			"specularImages": [[0, 1, 2, 3, 4, 5], [6, 7, 8, 9, 10, 11]],
			"irradianceCoefficients": [
				[0.1, 0.2, 0.3], [0, 0, 0], [0, 0, 0], [0, 0, 0], [0, 0, 0],
				[0, 0, 0], [0, 0, 0], [0, 0, 0], [0.4, 0.5, 0.6]
			]
		}]}},
		"scenes": [{"extensions": {"EXT_lights_image_based": {"light": 0}}}]
	})";

	const auto check = [](const fastgltf::Asset& asset) {
		REQUIRE(asset.imageBasedLights.size() == 1);
		const auto& light = asset.imageBasedLights.front();
		CHECK(light.name == "Studio");
		CHECK(light.intensity == 2.5f);
		CHECK(light.rotation[1] == Catch::Approx(0.7071068));
		CHECK(light.rotation[3] == Catch::Approx(0.7071068));
		CHECK(light.specularImageSize == 256);
		REQUIRE(light.specularImages.size() == 2);
		CHECK(light.specularImages[0] == std::array<std::size_t, 6>{0, 1, 2, 3, 4, 5});
		CHECK(light.specularImages[1] == std::array<std::size_t, 6>{6, 7, 8, 9, 10, 11});
		CHECK(light.irradianceCoefficients[0][0] == Catch::Approx(0.1));
		CHECK(light.irradianceCoefficients[8][2] == Catch::Approx(0.6));

		REQUIRE(asset.scenes.size() == 1);
		REQUIRE(asset.scenes[0].imageBasedLightIndex.has_value());
		CHECK(asset.scenes[0].imageBasedLightIndex.value() == 0);
		CHECK(fastgltf::validate(asset) == fastgltf::Error::None);
	};

	fastgltf::Parser parser(fastgltf::Extensions::EXT_lights_image_based);
	auto data = fastgltf::GltfDataString(json);
	auto asset = parser.loadGltfJson(data, {});
	REQUIRE(asset.error() == fastgltf::Error::None);
	check(asset.get());

	fastgltf::Exporter exporter;
	auto exported = exporter.writeGltfJson(asset.get());
	REQUIRE(exported.error() == fastgltf::Error::None);
	auto exportedData = fastgltf::GltfDataString(std::move(exported.get().output));
	auto reparsed = parser.loadGltfJson(exportedData, {});
	REQUIRE(reparsed.error() == fastgltf::Error::None);
	check(reparsed.get());

	reparsed->imageBasedLights.front().rotation = fastgltf::math::nquat(0, 1.5, 0, 0);
	CHECK(fastgltf::validate(reparsed.get()) == fastgltf::Error::InvalidGltf);
}

TEST_CASE("EXT_lights_image_based: a light missing a required member is rejected", "[gltf-loader]") {
	static constexpr std::array<std::string_view, 3> required = {
		R"("specularImageSize": 256)",
		R"("specularImages": [[0, 0, 0, 0, 0, 0]])",
		R"("irradianceCoefficients": [[0, 0, 0], [0, 0, 0], [0, 0, 0], [0, 0, 0], [0, 0, 0], [0, 0, 0], [0, 0, 0], [0, 0, 0], [0, 0, 0]])",
	};
	fastgltf::Parser parser(fastgltf::Extensions::EXT_lights_image_based);
	// The last iteration leaves out nothing and must parse.
	for (std::size_t missing = 0; missing <= required.size(); ++missing) {
		std::string light;
		for (std::size_t i = 0; i < required.size(); ++i) {
			if (i == missing)
				continue;
			if (!light.empty())
				light += ", ";
			light += required[i];
		}
		auto data = fastgltf::GltfDataString(R"({"asset": {"version": "2.0"}, "images": [{"uri": "0.png"}], "extensions": {"EXT_lights_image_based": {"lights": [{)" + light + "}]}}}");
		const auto expected = missing == required.size() ? fastgltf::Error::None : fastgltf::Error::InvalidGltf;
		CHECK(parser.loadGltfJson(data, {}).error() == expected);
	}
}

TEST_CASE("Extension KHR_materials_specular", "[gltf-loader]") {
	auto specularTest = sampleAssets / "Models" / "SpecularTest" / "glTF";
	fastgltf::GltfFileStream jsonData(specularTest / "SpecularTest.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_materials_specular);
	auto asset = parser.loadGltfJson(jsonData, specularTest, fastgltf::Options::None, fastgltf::Category::Materials);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->materials.size() >= 12);

	auto& materials = asset->materials;
	REQUIRE(materials[1].specular.has_value());
	REQUIRE(materials[1].specular->specularFactor == 0.0f);

	REQUIRE(materials[2].specular.has_value());
	REQUIRE(materials[2].specular->specularFactor == Catch::Approx(0.051269f));

	REQUIRE(materials[8].specular.has_value());
	REQUIRE(materials[8].specular->specularColorFactor[0] == Catch::Approx(0.051269f));
	REQUIRE(materials[8].specular->specularColorFactor[0] == Catch::Approx(0.051269f));
	REQUIRE(materials[8].specular->specularColorFactor[0] == Catch::Approx(0.051269f));

	REQUIRE(materials[12].specular.has_value());
	REQUIRE(materials[12].specular->specularColorTexture.has_value());
	REQUIRE(materials[12].specular->specularColorTexture.value().textureIndex == 2);
}

TEST_CASE("Extension KHR_materials_ior and KHR_materials_iridescence", "[gltf-loader]") {
	auto specularTest = sampleAssets / "Models" / "IridescenceDielectricSpheres" / "glTF";
	fastgltf::GltfFileStream jsonData(specularTest / "IridescenceDielectricSpheres.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_materials_iridescence | fastgltf::Extensions::KHR_materials_ior);
	auto asset = parser.loadGltfJson(jsonData, specularTest, fastgltf::Options::None, fastgltf::Category::Materials);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->materials.size() >= 50);

	auto& materials = asset->materials;
	REQUIRE(materials[0].iridescence.has_value());
	REQUIRE(materials[0].iridescence->iridescenceFactor == 1.0f);
	REQUIRE(materials[0].iridescence->iridescenceIor == 1.0f);
	REQUIRE(materials[0].iridescence->iridescenceThicknessMaximum == 100.0f);

	REQUIRE(materials[0].ior == 1.0f);

	REQUIRE(materials[7].ior == 1.17f);

	REQUIRE(materials[50].iridescence.has_value());
	REQUIRE(materials[50].iridescence->iridescenceFactor == 1.0f);
	REQUIRE(materials[50].iridescence->iridescenceIor == 1.17f);
	REQUIRE(materials[50].iridescence->iridescenceThicknessMaximum == 200.0f);
}

TEST_CASE("Extension KHR_materials_volume and KHR_materials_transmission", "[gltf-loader]") {
	auto beautifulGame = sampleAssets / "Models" / "ABeautifulGame" / "glTF";

	fastgltf::GltfFileStream jsonData(beautifulGame / "ABeautifulGame.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_materials_volume | fastgltf::Extensions::KHR_materials_transmission);
	auto asset = parser.loadGltfJson(jsonData, beautifulGame, fastgltf::Options::None, fastgltf::Category::Materials);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->materials.size() >= 5);

	auto& materials = asset->materials;
	REQUIRE(materials[5].volume.has_value());
	REQUIRE(materials[5].volume->thicknessFactor == Catch::Approx(0.2199999988079071f));
	REQUIRE(materials[5].volume->attenuationColor[0] == Catch::Approx(0.800000011920929f));
	REQUIRE(materials[5].volume->attenuationColor[1] == Catch::Approx(0.800000011920929f));
	REQUIRE(materials[5].volume->attenuationColor[2] == Catch::Approx(0.800000011920929f));

	REQUIRE(materials[5].transmission.has_value());
	REQUIRE(materials[5].transmission->transmissionFactor == 1.0f);
}

TEST_CASE("Extension KHR_materials_clearcoat", "[gltf-loader]") {
	auto clearcoatTest = sampleAssets / "Models" / "ClearCoatTest" / "glTF";
	fastgltf::GltfFileStream jsonData(clearcoatTest / "ClearCoatTest.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_materials_clearcoat);
	auto asset = parser.loadGltfJson(jsonData, clearcoatTest, fastgltf::Options::None, fastgltf::Category::Materials);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->materials.size() >= 7);

	auto& materials = asset->materials;
	REQUIRE(materials[1].clearcoat.has_value());
	REQUIRE(materials[1].clearcoat->clearcoatFactor == 1.0f);
	REQUIRE(materials[1].clearcoat->clearcoatRoughnessFactor == 0.03f);

	REQUIRE(materials[7].clearcoat.has_value());
	REQUIRE(materials[7].clearcoat->clearcoatFactor == 1.0f);
	REQUIRE(materials[7].clearcoat->clearcoatRoughnessFactor == 1.0f);
	REQUIRE(materials[7].clearcoat->clearcoatRoughnessTexture.has_value());
	REQUIRE(materials[7].clearcoat->clearcoatRoughnessTexture->textureIndex == 1);
	REQUIRE(materials[7].clearcoat->clearcoatRoughnessTexture->texCoordIndex == 0);
}

TEST_CASE("Extension KHR_materials_emissive_strength", "[gltf-loader]") {
	auto emissiveStrengthTest = sampleAssets / "Models" / "EmissiveStrengthTest" / "glTF";
	fastgltf::GltfFileStream jsonData(emissiveStrengthTest / "EmissiveStrengthTest.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_materials_emissive_strength);
	auto asset = parser.loadGltfJson(jsonData, emissiveStrengthTest);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->materials.size() >= 3);

	REQUIRE(asset->materials[0].emissiveStrength == 4.0f);
	REQUIRE(asset->materials[2].emissiveStrength == 2.0f);
}

TEST_CASE("Extension KHR_materials_sheen", "[gltf-loader]") {
	auto sheenChair = sampleAssets / "Models" / "SheenChair" / "glTF";
	fastgltf::GltfFileStream jsonData(sheenChair / "SheenChair.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_materials_sheen | fastgltf::Extensions::KHR_texture_transform);
	auto asset = parser.loadGltfJson(jsonData, sheenChair);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->materials.size() >= 5);

	auto& mat0 = asset->materials[0];
	REQUIRE(mat0.sheen);
	REQUIRE(mat0.sheen->sheenColorFactor == fastgltf::math::nvec3(1.0, 0.329, 0.1));
	REQUIRE(mat0.sheen->sheenRoughnessFactor == 0.8f);
}

TEST_CASE("Extension KHR_materials_unlit", "[gltf-loader]") {
	auto unlitTest = sampleAssets / "Models" / "UnlitTest" / "glTF";
	fastgltf::GltfFileStream jsonData(unlitTest / "UnlitTest.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_materials_unlit);
	auto asset = parser.loadGltfJson(jsonData, unlitTest);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->materials.size() == 2);
	REQUIRE(asset->materials[0].unlit);
	REQUIRE(asset->materials[1].unlit);
}

TEST_CASE("Extension KHR_materials_anisotropy", "[gltf-loader]") {
	auto carbonFibre = sampleAssets / "Models" / "CarbonFibre" / "glTF";
	fastgltf::GltfFileStream jsonData(carbonFibre / "CarbonFibre.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_materials_anisotropy);
	auto asset = parser.loadGltfJson(jsonData, carbonFibre);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->materials.size() == 1);
	auto& anisotropy = asset->materials[0].anisotropy;
	REQUIRE(anisotropy);
	REQUIRE(anisotropy->anisotropyStrength == 0.5f);
	REQUIRE(anisotropy->anisotropyRotation == 0.0f);
	REQUIRE(anisotropy->anisotropyTexture.has_value());
	REQUIRE(anisotropy->anisotropyTexture->textureIndex == 2);
}

TEST_CASE("Extension EXT_mesh_gpu_instancing", "[gltf-loader]") {
	auto simpleInstancingTest = sampleAssets / "Models" / "SimpleInstancing" / "glTF";

	fastgltf::GltfFileStream jsonData(simpleInstancingTest / "SimpleInstancing.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::EXT_mesh_gpu_instancing);
	auto asset = parser.loadGltfJson(jsonData, simpleInstancingTest, fastgltf::Options::None, fastgltf::Category::Accessors | fastgltf::Category::Nodes);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->accessors.size() >= 6);
	REQUIRE(asset->nodes.size() >= 1);

	auto& nodes = asset->nodes;
	REQUIRE(nodes[0].instancingAttributes.size() == 3u);
	REQUIRE(nodes[0].findInstancingAttribute("TRANSLATION") != nodes[0].instancingAttributes.cend());
	REQUIRE(nodes[0].findInstancingAttribute("SCALE") != nodes[0].instancingAttributes.cend());
	REQUIRE(nodes[0].findInstancingAttribute("ROTATION") != nodes[0].instancingAttributes.cend());
}

TEST_CASE("Extension KHR_materials_pbrSpecularGlossiness", "[gltf-loader]") {
	auto specularGlossinessTest = sampleAssets / "Models" / "SpecGlossVsMetalRough" / "glTF";
	fastgltf::GltfFileStream jsonData(specularGlossinessTest / "SpecGlossVsMetalRough.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_materials_pbrSpecularGlossiness | fastgltf::Extensions::KHR_materials_specular);
	auto asset = parser.loadGltfJson(jsonData, specularGlossinessTest);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->materials.size() == 4);

	auto& materials = asset->materials;
	REQUIRE(materials[0].specularGlossiness.has_value());
	REQUIRE(materials[0].specularGlossiness->diffuseFactor == fastgltf::math::nvec4(1));
	REQUIRE(materials[0].specularGlossiness->specularFactor == fastgltf::math::nvec3(1));
	REQUIRE(materials[0].specularGlossiness->glossinessFactor == 1.0f);
	REQUIRE(materials[0].specularGlossiness->diffuseTexture.has_value());
	REQUIRE(materials[0].specularGlossiness->diffuseTexture.value().textureIndex == 5);
	REQUIRE(materials[0].specularGlossiness->specularGlossinessTexture.has_value());
	REQUIRE(materials[0].specularGlossiness->specularGlossinessTexture.value().textureIndex == 6);

	REQUIRE(materials[3].specularGlossiness.has_value());
	REQUIRE(materials[3].specularGlossiness->diffuseFactor == fastgltf::math::nvec4(1));
	REQUIRE(materials[3].specularGlossiness->specularFactor == fastgltf::math::nvec3(0));
	REQUIRE(materials[3].specularGlossiness->glossinessFactor == 0.0f);
	REQUIRE(materials[3].specularGlossiness->diffuseTexture.has_value());
	REQUIRE(materials[3].specularGlossiness->diffuseTexture.value().textureIndex == 7);
}

// TODO: Add tests for MSFT_packing_* extensions

TEST_CASE("Extension KHR_materials_dispersion", "[gltf-loader]") {
	constexpr std::string_view json = R"({
		"asset": { "version": "2.0" },
		"extensionsUsed": ["KHR_materials_dispersion"],
		"materials": [{
			"extensions": {
				"KHR_materials_dispersion": {
					"dispersion": 0.1
				}
			}
		}]
	})";
	auto data = fastgltf::GltfDataString(json);
	fastgltf::Parser parser(fastgltf::Extensions::KHR_materials_dispersion);
	auto asset = parser.loadGltfJson(data, {});
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->materials.size() == 1);
	REQUIRE(asset->materials.front().dispersion == 0.1f);
}

TEST_CASE("Single-value material extensions keep their presence", "[gltf-loader]") {
	// An extension block that holds the spec default, or omits its value, is still present.
	constexpr std::string_view json = R"({
		"asset": { "version": "2.0" },
		"extensionsUsed": ["KHR_materials_ior", "KHR_materials_emissive_strength", "KHR_materials_dispersion"],
		"materials": [
			{},
			{ "extensions": { "KHR_materials_ior": {} } },
			{ "extensions": { "KHR_materials_ior": { "ior": 1.5 } } },
			{ "extensions": { "KHR_materials_emissive_strength": {} } },
			{ "extensions": { "KHR_materials_dispersion": {} } },
			{ "extensions": {
				"KHR_materials_ior": { "ior": 1.2 },
				"KHR_materials_emissive_strength": { "emissiveStrength": 3 },
				"KHR_materials_dispersion": { "dispersion": 0.5 }
			} }
		]
	})";
	using opt = fastgltf::optional<fastgltf::num>;
	struct Expected { opt ior, emissiveStrength, dispersion; };
	const std::vector<Expected> expected {
		{},
		{ .ior = 1.5f },
		{ .ior = 1.5f },
		{ .emissiveStrength = 1.0f },
		{ .dispersion = 0.0f },
		{ .ior = 1.2f, .emissiveStrength = 3.0f, .dispersion = 0.5f },
	};

	const auto check = [&](const fastgltf::Asset& asset) {
		REQUIRE(fastgltf::validate(asset) == fastgltf::Error::None);
		REQUIRE(asset.materials.size() == expected.size());
		for (std::size_t i = 0; i < expected.size(); ++i) {
			CAPTURE(i);
			CHECK(asset.materials[i].ior == expected[i].ior);
			CHECK(asset.materials[i].emissiveStrength == expected[i].emissiveStrength);
			CHECK(asset.materials[i].dispersion == expected[i].dispersion);
		}
	};

	fastgltf::Parser parser(fastgltf::Extensions::KHR_materials_ior |
		fastgltf::Extensions::KHR_materials_emissive_strength | fastgltf::Extensions::KHR_materials_dispersion);
	auto data = fastgltf::GltfDataString(json);
	auto asset = parser.loadGltfJson(data, {});
	REQUIRE(asset.error() == fastgltf::Error::None);
	check(asset.get());

	fastgltf::Exporter exporter;
	auto exported = exporter.writeGltfJson(asset.get());
	REQUIRE(exported.error() == fastgltf::Error::None);
	auto exportedData = fastgltf::GltfDataString(std::move(exported.get().output));
	auto reparsed = parser.loadGltfJson(exportedData, {});
	REQUIRE(reparsed.error() == fastgltf::Error::None);
	check(reparsed.get());
}

TEST_CASE("Extension KHR_materials_variant", "[gltf-loader]") {
	auto velvetSofa = sampleAssets / "Models" / "GlamVelvetSofa" / "glTF";

	fastgltf::GltfFileStream jsonData(velvetSofa / "GlamVelvetSofa.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_materials_variants | fastgltf::Extensions::KHR_texture_transform);
	auto asset = parser.loadGltfJson(jsonData, velvetSofa, fastgltf::Options::None);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->materialVariants.size() == 5);
	CHECK(asset->materialVariants[0] == "Champagne");
	CHECK(asset->materialVariants[1] == "Navy");
	CHECK(asset->materialVariants[2] == "Gray");
	CHECK(asset->materialVariants[3] == "Black");
	CHECK(asset->materialVariants[4] == "Pale Pink");

	REQUIRE(asset->meshes.size() >= 2);
	REQUIRE(asset->meshes[1].primitives.size() == 1);

	auto& primitive = asset->meshes[1].primitives[0];
	REQUIRE(primitive.mappings.size() == 5);

	const auto checkHasMapping = [&](const std::size_t variantIndex, const std::size_t materialIndex) {
		for (const auto& [variant, material] : primitive.mappings) {
			if (variant == variantIndex && material == materialIndex)
				return true;
		}
		return false;
	};
	CHECK(checkHasMapping(0, 2));
	CHECK(checkHasMapping(1, 3));
	CHECK(checkHasMapping(2, 4));
	CHECK(checkHasMapping(3, 5));
	CHECK(checkHasMapping(4, 6));
}

TEST_CASE("Extension GODOT_single_root", "[gltf-loader]") {
	fastgltf::Parser parser(fastgltf::Extensions::GODOT_single_root);
	auto godotSingleRootValid = path / "godot_single_root_valid.gltf";
	fastgltf::GltfFileStream jsonData(godotSingleRootValid);
	REQUIRE(jsonData.isOpen());
	auto asset = parser.loadGltfJson(jsonData, godotSingleRootValid, fastgltf::Options::DecomposeNodeMatrices);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);
	SECTION("Valid") {
		REQUIRE(asset->extensionsUsed.size() == 1);
		REQUIRE(asset->extensionsUsed[0] == "GODOT_single_root");
		REQUIRE(asset->scenes.size() == 1);
		REQUIRE(asset->defaultScene == 0U);
		REQUIRE(asset->scenes[0].nodeIndices.size() == 1);
		REQUIRE(asset->scenes[0].nodeIndices[0] == 0);
		REQUIRE(std::holds_alternative<fastgltf::TRS>(asset->nodes[0].transform));
		fastgltf::TRS trs = std::get<fastgltf::TRS>(asset->nodes[0].transform);
		fastgltf::TRS defaultTRS;
		REQUIRE(trs.rotation == defaultTRS.rotation);
		REQUIRE(trs.scale == defaultTRS.scale);
		REQUIRE(trs.translation == defaultTRS.translation);
	}
	SECTION("Invalid - multiple scenes")
	{
		asset->scenes.push_back({{1}, "Another Scene"});
		REQUIRE(asset->scenes.size() == 2);
		REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::InvalidGltf);
		asset->scenes.pop_back();
		REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);
	}
	SECTION("Invalid - DefaultScene is non-zero")
	{
		asset->defaultScene = 1;
		REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::InvalidGltf);
		asset->defaultScene = 0;
		REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);
	}
	SECTION("Invalid - scene with non-zero nodeIndex")
	{
		asset->scenes[0].nodeIndices[0] = 1;
		REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::InvalidGltf);
		asset->scenes[0].nodeIndices[0] = 0;
		REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);
	}
	SECTION("Invalid - scene with multiple root nodes")
	{
		asset->scenes[0].nodeIndices.push_back(1);
		REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::InvalidGltf);
		asset->scenes[0].nodeIndices.pop_back();
		REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);
	}
	SECTION("Invalid - root node with non-default transform")
	{
		asset->nodes[0].transform = fastgltf::TRS{
			fastgltf::math::fvec3(1.0f),
			fastgltf::math::fquat(1.0f, 1.0f, 1.0f, 1.0f),
			fastgltf::math::fvec3(0.5f)
		};
		REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::InvalidGltf);
		asset->nodes[0].transform = fastgltf::TRS{};
		REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);
	}
}

TEST_CASE("KHR_materials_diffuse_transmission", "[gltf-loader]") {
	auto diffuseTransmissionTest = sampleAssets / "Models" / "DiffuseTransmissionTest" / "glTF" / "DiffuseTransmissionTest.gltf";
	fastgltf::GltfFileStream jsonData(diffuseTransmissionTest);
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_materials_diffuse_transmission | fastgltf::Extensions::KHR_materials_unlit | fastgltf::Extensions::KHR_lights_punctual);
	auto asset = parser.loadGltfJson(jsonData, diffuseTransmissionTest);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);
	REQUIRE(asset->materials.size() == 29);

	REQUIRE(asset->materials[0].diffuseTransmission);
	REQUIRE(asset->materials[0].diffuseTransmission->diffuseTransmissionFactor == 0.0f);
	REQUIRE(asset->materials[0].diffuseTransmission->diffuseTransmissionTexture == std::nullopt);
	REQUIRE(asset->materials[0].diffuseTransmission->diffuseTransmissionColorFactor == fastgltf::math::nvec3(1.0f));
	REQUIRE(asset->materials[0].diffuseTransmission->diffuseTransmissionColorTexture == std::nullopt);

	REQUIRE(asset->materials[1].diffuseTransmission);
	REQUIRE(asset->materials[1].diffuseTransmission->diffuseTransmissionFactor == 0.25f);
	REQUIRE(asset->materials[1].diffuseTransmission->diffuseTransmissionTexture == std::nullopt);
	REQUIRE(asset->materials[1].diffuseTransmission->diffuseTransmissionColorFactor == fastgltf::math::nvec3(1.0f));
	REQUIRE(asset->materials[1].diffuseTransmission->diffuseTransmissionColorTexture == std::nullopt);

	REQUIRE(!asset->materials[20].diffuseTransmission);
}

TEST_CASE("Extension KHR_implicit_shapes", "[gltf-loader]") {
	if (!std::filesystem::exists(physicsSampleAssets)) {
		SKIP("glTF-Physics is required for these tests");
	}

	auto shapeTypes = physicsSampleAssets / "samples" / "ShapeTypes" / "ShapeTypes.gltf";

	fastgltf::GltfFileStream jsonData(shapeTypes);
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_implicit_shapes | fastgltf::Extensions::KHR_lights_punctual);
	auto asset = parser.loadGltfJson(jsonData, shapeTypes.parent_path());
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->shapes.size() == 7);

	const auto& box0 = asset->shapes.at(0).data;
	REQUIRE(std::holds_alternative<fastgltf::BoxShape>(box0));
	std::visit(fastgltf::visitor {
		[](const fastgltf::BoxShape& box) {
			REQUIRE(box.size.x() == Catch::Approx(0.5285500288009644));
			REQUIRE(box.size.y() == Catch::Approx(1));
			REQUIRE(box.size.z() == Catch::Approx(0.5285500288009644));
		},
		[](const auto&) {
			FAIL("Got wrong variant case");
		}
	}, box0);

	const auto& sphere4 = asset->shapes.at(4).data;
	REQUIRE(std::holds_alternative<fastgltf::SphereShape>(sphere4));
	std::visit(fastgltf::visitor{
		[](const fastgltf::SphereShape& sphere) {
			REQUIRE(sphere.radius == Catch::Approx(0.3417187615099374));
		},
		[](const auto&) {
			FAIL("Got wrong variant case");
		}
	}, sphere4);

	const auto& capsule6 = asset->shapes.at(6).data;
	REQUIRE(std::holds_alternative<fastgltf::CapsuleShape>(capsule6));
	std::visit(fastgltf::visitor {
		[](const fastgltf::CapsuleShape& capsule) {
			REQUIRE(capsule.height == Catch::Approx(0.6000000238418579));
			REQUIRE(capsule.radiusBottom == Catch::Approx(0.25));
			REQUIRE(capsule.radiusTop == Catch::Approx(0.4000000059604645));
		},
		[](const auto&) {
			FAIL("Got wrong variant case");
		}
	}, capsule6);

	const auto& cylinder2 = asset->shapes.at(2).data;
	REQUIRE(std::holds_alternative<fastgltf::CylinderShape>(cylinder2));
	std::visit(fastgltf::visitor {
		[](const fastgltf::CylinderShape& cylinder) {
			REQUIRE(cylinder.height == Catch::Approx(0.06662015616893768));
			REQUIRE(cylinder.radiusBottom == Catch::Approx(0.15483441948890686));
			REQUIRE(cylinder.radiusTop == Catch::Approx(0.15483441948890686));
		},
		[](const auto&) {
			FAIL("Got wrong variant case");
		}
	}, cylinder2);
}

TEST_CASE("Extension KHR_physics_rigid_bodies simple", "[gltf-loader]") {
	if (!std::filesystem::exists(physicsSampleAssets)) {
		SKIP("glTF-Physics is required for these tests");
	}

	auto shapeTypes = physicsSampleAssets / "samples" / "ShapeTypes" / "ShapeTypes.gltf";

	fastgltf::GltfFileStream jsonData(shapeTypes);
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_physics_rigid_bodies | fastgltf::Extensions::KHR_lights_punctual);
	auto asset = parser.loadGltfJson(jsonData, shapeTypes.parent_path());
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->physicsMaterials.size() == 1);
	const auto& material = asset->physicsMaterials.at(0);
	REQUIRE(material.staticFriction == Catch::Approx(0.5));
	REQUIRE(material.dynamicFriction == Catch::Approx(0.5));
	REQUIRE(material.restitution == Catch::Approx(0));

	REQUIRE(asset->collisionFilters.size() == 1);
	const auto& filter = asset->collisionFilters.at(0);
	REQUIRE(filter.collisionSystems.size() == 1);
	REQUIRE(filter.collisionSystems.at(0) == "System_0");
	REQUIRE(filter.collideWithSystems.size() == 1);
	REQUIRE(filter.collideWithSystems.at(0) == "System_0");
	REQUIRE(filter.notCollideWithSystems.size() == 0);

	REQUIRE(asset->physicsJoints.size() == 0);

	const auto& node = asset->nodes.at(0);

	REQUIRE(node.physicsRigidBody);
	REQUIRE(node.physicsRigidBody->motion.has_value());
	REQUIRE(node.physicsRigidBody->motion->mass == 1);
	REQUIRE(!node.physicsRigidBody->motion->inertialDiagonal.has_value());
	REQUIRE(!node.physicsRigidBody->motion->inertialOrientation.has_value());

	REQUIRE(node.physicsRigidBody->collider.has_value());
	REQUIRE(node.physicsRigidBody->collider->geometry.shape.has_value());
	REQUIRE(node.physicsRigidBody->collider->geometry.shape == std::size_t(0));
	REQUIRE(!node.physicsRigidBody->collider->geometry.mesh.has_value());
	REQUIRE(node.physicsRigidBody->collider->physicsMaterial == std::size_t(0));
	REQUIRE(node.physicsRigidBody->collider->collisionFilter == std::size_t(0));

	REQUIRE(!node.physicsRigidBody->trigger.has_value());
	REQUIRE(!node.physicsRigidBody->joint.has_value());


	const auto& node9 = asset->nodes.at(9);

	REQUIRE(node9.physicsRigidBody);
	REQUIRE(!node9.physicsRigidBody->motion.has_value());
	REQUIRE(!node9.physicsRigidBody->collider.has_value());

	REQUIRE(node9.physicsRigidBody->trigger.has_value());
	REQUIRE(std::holds_alternative<fastgltf::GeometryTrigger>(*node9.physicsRigidBody->trigger));
	std::visit(fastgltf::visitor{
		[](const fastgltf::GeometryTrigger& geo) {
			REQUIRE(geo.geometry.convexHull);
			REQUIRE(geo.geometry.mesh == 7);
			REQUIRE(geo.collisionFilter.has_value());
			REQUIRE(geo.collisionFilter == 0);
		},
		[]([[maybe_unused]] const auto&) {
			FAIL("Got wrong variant case");
		}
	}, *node9.physicsRigidBody->trigger);

	REQUIRE(!node9.physicsRigidBody->joint.has_value());
}

TEST_CASE("Extension KHR_physics_rigid_bodies complex", "[gltf-loader]") {
	if (!std::filesystem::exists(physicsSampleAssets)) {
		SKIP("glTF-Physics is required for these tests");
	}

	auto shapeTypes = physicsSampleAssets / "samples" / "Robot_skinned" / "Robot_skinned.gltf";

	fastgltf::GltfFileStream jsonData(shapeTypes);
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_physics_rigid_bodies | fastgltf::Extensions::KHR_lights_punctual);
	auto asset = parser.loadGltfJson(jsonData, shapeTypes.parent_path());
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->physicsMaterials.size() == 1);
	REQUIRE(asset->collisionFilters.size() == 3);
	REQUIRE(asset->physicsJoints.size() == 10);

	const auto& material = asset->physicsMaterials.at(0);
	REQUIRE(material.staticFriction == Catch::Approx(0.5));
	REQUIRE(material.dynamicFriction == Catch::Approx(0.5));
	REQUIRE(material.restitution == Catch::Approx(0));

	const auto& filter0 = asset->collisionFilters.at(0);
	REQUIRE(filter0.collisionSystems.size() == 1);
	REQUIRE(filter0.collisionSystems.at(0) == "System_0");
	REQUIRE(filter0.collideWithSystems.size() == 1);
	REQUIRE(filter0.collideWithSystems.at(0) == "System_0");
	REQUIRE(filter0.notCollideWithSystems.size() == 0);

	const auto& filter2 = asset->collisionFilters.at(2);
	REQUIRE(filter2.collisionSystems.size() == 2);
	REQUIRE(filter2.collisionSystems.at(0) == "System_0");
	REQUIRE(filter2.collisionSystems.at(1) == "System_1");
	REQUIRE(filter2.collideWithSystems.size() == 2);
	REQUIRE(filter2.collideWithSystems.at(0) == "System_0");
	REQUIRE(filter2.collideWithSystems.at(1) == "System_1");
	REQUIRE(filter0.notCollideWithSystems.size() == 0);

	const auto& joint0 = asset->physicsJoints.at(0);
	REQUIRE(joint0.limits.size() == 5);

	const auto& limit0 = joint0.limits.at(0);
	REQUIRE(limit0.linearAxes.size() == 1);
	REQUIRE(limit0.linearAxes.at(0) == 0);
	REQUIRE(limit0.angularAxes.size() == 0);
	REQUIRE(limit0.min == Catch::Approx(0));
	REQUIRE(limit0.max == Catch::Approx(0));
	REQUIRE(!limit0.stiffness.has_value());

	const auto limit4 = joint0.limits.at(4);
	REQUIRE(limit4.linearAxes.size() == 0);
	REQUIRE(limit4.angularAxes.size() == 1);
	REQUIRE(limit4.angularAxes.at(0) == 1);
	REQUIRE(limit4.min == Catch::Approx(0));
	REQUIRE(limit4.max == Catch::Approx(0));
	REQUIRE(!limit4.stiffness.has_value());

	REQUIRE(joint0.drives.size() == 1);
	const auto& drive0 = joint0.drives.at(0);

	REQUIRE(drive0.type == fastgltf::DriveType::Angular);
	REQUIRE(drive0.mode == fastgltf::DriveMode::Acceleration);
	REQUIRE(drive0.axis == 0);
	REQUIRE(drive0.positionTarget == Catch::Approx(0));
	REQUIRE(drive0.velocityTarget == Catch::Approx(-2));
	REQUIRE(drive0.stiffness == Catch::Approx(0));
	REQUIRE(drive0.damping == Catch::Approx(100));

	const auto& joint9 = asset->physicsJoints.at(9);
	REQUIRE(joint9.limits.size() == 3);

	const auto& limit1 = joint9.limits.at(1);
	REQUIRE(limit1.linearAxes.size() == 1);
	REQUIRE(limit1.linearAxes.at(0) == 2);
	REQUIRE(limit1.angularAxes.size() == 0);
	REQUIRE(limit1.min == Catch::Approx(0));
	REQUIRE(limit1.max == Catch::Approx(0));
	REQUIRE(!limit1.stiffness.has_value());

	REQUIRE(joint9.drives.size() == 0);

	const auto& node8 = asset->nodes.at(8);
	REQUIRE(node8.physicsRigidBody);
	REQUIRE(!node8.physicsRigidBody->collider.has_value());
	REQUIRE(!node8.physicsRigidBody->motion.has_value());
	REQUIRE(!node8.physicsRigidBody->trigger.has_value());
	REQUIRE(node8.physicsRigidBody->joint.has_value());
	const auto& joint = *node8.physicsRigidBody->joint;
	REQUIRE(joint.connectedNode == 7);
	REQUIRE(joint.joint == 0);
	REQUIRE(joint.enableCollision == false);
}

TEST_CASE("Extension KHR_node_visibility", "[gltf-loader]") {
	fastgltf::Parser parser(fastgltf::Extensions::KHR_node_visibility);
	auto khrNodeVisibilityValid = path / "khr_node_visibility_valid.gltf";
	fastgltf::GltfFileStream jsonData(khrNodeVisibilityValid);
	REQUIRE(jsonData.isOpen());
	auto asset = parser.loadGltfJson(jsonData, khrNodeVisibilityValid);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->nodes.size() == 3);
	REQUIRE(asset->nodes[0].visible); // If KHR_node_visibility extension is not present, nodes are visible by default.
	REQUIRE(asset->nodes[1].visible);
	REQUIRE(!asset->nodes[2].visible);
}

TEST_CASE("Extension KHR_node_selectability", "[gltf-loader]") {
	fastgltf::Parser parser(fastgltf::Extensions::KHR_node_selectability);
	auto khrNodeSelectabilityValid = path / "khr_node_selectability_valid.gltf";
	fastgltf::GltfFileStream jsonData(khrNodeSelectabilityValid);
	REQUIRE(jsonData.isOpen());
	auto asset = parser.loadGltfJson(jsonData, khrNodeSelectabilityValid);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->nodes.size() == 3);
	REQUIRE(asset->nodes[0].selectable); // If KHR_node_selectability extension is not present, nodes are selectable by default.
	REQUIRE(asset->nodes[1].selectable);
	REQUIRE(!asset->nodes[2].selectable);
}

TEST_CASE("Extension KHR_node_hoverability", "[gltf-loader]") {
	fastgltf::Parser parser(fastgltf::Extensions::KHR_node_hoverability);
	auto khrNodeHoverabilityValid = path / "khr_node_hoverability_valid.gltf";
	fastgltf::GltfFileStream jsonData(khrNodeHoverabilityValid);
	REQUIRE(jsonData.isOpen());
	auto asset = parser.loadGltfJson(jsonData, khrNodeHoverabilityValid);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->nodes.size() == 3);
	REQUIRE(asset->nodes[0].hoverable); // If KHR_node_hoverability extension is not present, nodes are hoverable by default.
	REQUIRE(asset->nodes[1].hoverable);
	REQUIRE(!asset->nodes[2].hoverable);
}

TEST_CASE("Extension KHR_materials_retroreflection", "[gltf-loader]") {
	auto trafficCone = sampleAssets / "Models" / "TrafficCone" / "glTF";
	fastgltf::GltfFileStream jsonData(trafficCone / "TrafficCone.gltf");
	REQUIRE(jsonData.isOpen());

	auto asset = fastgltf::Parser(fastgltf::Extensions::KHR_materials_retroreflection)
		.loadGltfJson(jsonData, trafficCone);
	REQUIRE(asset.has_value());
	CHECK(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->materials.size() >= 2);
	auto& mat = asset->materials[1];
	REQUIRE(mat.retroreflection.has_value());
	CHECK(mat.retroreflection->retroreflectionFactor == 1.0);
	REQUIRE(mat.retroreflection->retroreflectionTexture.has_value());
	CHECK(mat.retroreflection->retroreflectionTexture->textureIndex == 6);
	CHECK(mat.retroreflection->retroreflectionTexture->texCoordIndex == 0);
}

// A minimal asset with one KHR_gaussian_splatting primitive. The extension object and the
// primitive mode are parameters so the same accessor layout can be reused by the positive
TEST_CASE("Extension KHR_gaussian_splatting", "[gltf-loader]") {
	constexpr std::string_view json = R"({
		"asset": { "version": "2.0" },
		"extensionsUsed": ["KHR_gaussian_splatting"],
		"accessors": [
			{ "componentType": 5126, "count": 1, "type": "VEC3", "min": [0, 0, 0], "max": [0, 0, 0] },
			{ "componentType": 5126, "count": 1, "type": "VEC4" },
			{ "componentType": 5126, "count": 1, "type": "VEC3" },
			{ "componentType": 5126, "count": 1, "type": "SCALAR" }
		],
		"meshes": [{
			"primitives": [{
				"attributes": {
					"POSITION": 0,
					"KHR_gaussian_splatting:ROTATION": 1,
					"KHR_gaussian_splatting:SCALE": 2,
					"KHR_gaussian_splatting:OPACITY": 3,
					"KHR_gaussian_splatting:SH_DEGREE_0_COEF_0": 2
				},
				"mode": 0,
				"extensions": {
					"KHR_gaussian_splatting": {
						"kernel": "ellipse",
						"colorSpace": "srgb_rec709_display"
					}
				}
			}]
		}]
	})";
	auto data = fastgltf::GltfDataString(json);
	fastgltf::Parser parser(fastgltf::Extensions::KHR_gaussian_splatting);
	auto asset = parser.loadGltfJson(data, {});
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->meshes.size() == 1);
	REQUIRE(asset->meshes.front().primitives.size() == 1);
	const auto& primitive = asset->meshes.front().primitives.front();
	REQUIRE(primitive.type == fastgltf::PrimitiveType::Points);
	REQUIRE(primitive.gaussianSplatting.has_value());
	CHECK(primitive.gaussianSplatting->kernel == fastgltf::GaussianKernel::Ellipse);
	CHECK(primitive.gaussianSplatting->colorSpace == fastgltf::ColorSpace::srgb_rec709_display);
	// projection and sortingMethod are optional and have to default when absent.
	CHECK(primitive.gaussianSplatting->projection == fastgltf::Projection::Perspective);
	CHECK(primitive.gaussianSplatting->sortingMethod == fastgltf::SortingMethod::CameraDistance);
}

TEST_CASE("KHR_gaussian_splatting: explicit projection and sortingMethod", "[gltf-loader]") {
	constexpr std::string_view json = R"({
		"asset": { "version": "2.0" },
		"extensionsUsed": ["KHR_gaussian_splatting"],
		"accessors": [
			{ "componentType": 5126, "count": 1, "type": "VEC3", "min": [0, 0, 0], "max": [0, 0, 0] },
			{ "componentType": 5126, "count": 1, "type": "VEC4" },
			{ "componentType": 5126, "count": 1, "type": "VEC3" },
			{ "componentType": 5126, "count": 1, "type": "SCALAR" }
		],
		"meshes": [{
			"primitives": [{
				"attributes": {
					"POSITION": 0,
					"KHR_gaussian_splatting:ROTATION": 1,
					"KHR_gaussian_splatting:SCALE": 2,
					"KHR_gaussian_splatting:OPACITY": 3,
					"KHR_gaussian_splatting:SH_DEGREE_0_COEF_0": 2
				},
				"mode": 0,
				"extensions": {
					"KHR_gaussian_splatting": {
						"kernel": "ellipse",
						"colorSpace": "lin_rec709_display",
						"projection": "perspective",
						"sortingMethod": "cameraDistance"
					}
				}
			}]
		}]
	})";
	auto data = fastgltf::GltfDataString(json);
	fastgltf::Parser parser(fastgltf::Extensions::KHR_gaussian_splatting);
	auto asset = parser.loadGltfJson(data, {});
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	const auto check = [](const fastgltf::Asset& asset) {
		const auto& primitive = asset.meshes.front().primitives.front();
		REQUIRE(primitive.gaussianSplatting.has_value());
		CHECK(primitive.gaussianSplatting->colorSpace == fastgltf::ColorSpace::lin_rec709_display);
		CHECK(primitive.gaussianSplatting->projection == fastgltf::Projection::Perspective);
		CHECK(primitive.gaussianSplatting->sortingMethod == fastgltf::SortingMethod::CameraDistance);
	};
	check(asset.get());

	fastgltf::Exporter exporter;
	auto exported = exporter.writeGltfJson(asset.get());
	REQUIRE(exported.error() == fastgltf::Error::None);
	auto exportedData = fastgltf::GltfDataString(std::move(exported.get().output));
	auto reparsed = parser.loadGltfJson(exportedData, {});
	REQUIRE(reparsed.error() == fastgltf::Error::None);
	check(reparsed.get());
}

TEST_CASE("KHR_gaussian_splatting: missing required field is rejected", "[gltf-loader]") {
	// colorSpace is required by the extension, so parsing has to fail instead of defaulting it.
	constexpr std::string_view json = R"({
		"asset": { "version": "2.0" },
		"extensionsUsed": ["KHR_gaussian_splatting"],
		"accessors": [
			{ "componentType": 5126, "count": 1, "type": "VEC3", "min": [0, 0, 0], "max": [0, 0, 0] },
			{ "componentType": 5126, "count": 1, "type": "VEC4" },
			{ "componentType": 5126, "count": 1, "type": "VEC3" },
			{ "componentType": 5126, "count": 1, "type": "SCALAR" }
		],
		"meshes": [{
			"primitives": [{
				"attributes": {
					"POSITION": 0,
					"KHR_gaussian_splatting:ROTATION": 1,
					"KHR_gaussian_splatting:SCALE": 2,
					"KHR_gaussian_splatting:OPACITY": 3,
					"KHR_gaussian_splatting:SH_DEGREE_0_COEF_0": 2
				},
				"mode": 0,
				"extensions": {
					"KHR_gaussian_splatting": {
						"kernel": "ellipse"
					}
				}
			}]
		}]
	})";
	auto data = fastgltf::GltfDataString(json);
	fastgltf::Parser parser(fastgltf::Extensions::KHR_gaussian_splatting);
	auto asset = parser.loadGltfJson(data, {});
	CHECK(asset.error() == fastgltf::Error::InvalidGltf);
}

TEST_CASE("KHR_gaussian_splatting: non-points primitive fails validation", "[gltf-loader]") {
	// The extension is only defined for point primitives, so validate() has to reject lines.
	constexpr std::string_view json = R"({
		"asset": { "version": "2.0" },
		"extensionsUsed": ["KHR_gaussian_splatting"],
		"accessors": [
			{ "componentType": 5126, "count": 1, "type": "VEC3", "min": [0, 0, 0], "max": [0, 0, 0] },
			{ "componentType": 5126, "count": 1, "type": "VEC4" },
			{ "componentType": 5126, "count": 1, "type": "VEC3" },
			{ "componentType": 5126, "count": 1, "type": "SCALAR" }
		],
		"meshes": [{
			"primitives": [{
				"attributes": {
					"POSITION": 0,
					"KHR_gaussian_splatting:ROTATION": 1,
					"KHR_gaussian_splatting:SCALE": 2,
					"KHR_gaussian_splatting:OPACITY": 3,
					"KHR_gaussian_splatting:SH_DEGREE_0_COEF_0": 2
				},
				"mode": 1,
				"extensions": {
					"KHR_gaussian_splatting": {
						"kernel": "ellipse",
						"colorSpace": "srgb_rec709_display"
					}
				}
			}]
		}]
	})";
	auto data = fastgltf::GltfDataString(json);
	fastgltf::Parser parser(fastgltf::Extensions::KHR_gaussian_splatting);
	auto asset = parser.loadGltfJson(data, {});
	REQUIRE(asset.error() == fastgltf::Error::None);
	CHECK(fastgltf::validate(asset.get()) == fastgltf::Error::InvalidGltf);
}

TEST_CASE("Extension KHR_animation_pointer", "[gltf-loader]") {
	constexpr std::string_view json = R"({
		"asset": {"version": "2.0"},
		"extensionsUsed": ["KHR_animation_pointer"],
		"materials": [{}],
		"accessors": [
			{"componentType": 5126, "count": 2, "type": "SCALAR"},
			{"componentType": 5126, "count": 2, "type": "VEC3"}
		],
		"nodes": [{}],
		"animations": [{
			"samplers": [{"input": 0, "output": 1}],
			"channels": [
				{"sampler": 0, "target": {"node": 0, "path": "translation"}},
				{"sampler": 0, "target": {"path": "pointer", "extensions": {"KHR_animation_pointer": {"pointer": "/materials/0/emissiveFactor"}}}}
			]
		}]
	})";

	SECTION("Enabled") {
		fastgltf::Parser parser(fastgltf::Extensions::KHR_animation_pointer);
		const auto check = [](const fastgltf::Asset& asset) {
			CHECK(fastgltf::validate(asset) == fastgltf::Error::None);
			REQUIRE(asset.animations.size() == 1);
			const auto& channels = asset.animations[0].channels;
			REQUIRE(channels.size() == 2);
			CHECK(channels[0].path == fastgltf::AnimationPath::Translation);
			CHECK(channels[0].pointer.empty());
			CHECK(channels[1].path == fastgltf::AnimationPath::Pointer);
			CHECK(!channels[1].nodeIndex.has_value());
			CHECK(channels[1].pointer == "/materials/0/emissiveFactor");
		};

		auto data = fastgltf::GltfDataString(json);
		auto asset = parser.loadGltfJson(data, {});
		REQUIRE(asset.error() == fastgltf::Error::None);
		check(asset.get());

		fastgltf::Exporter exporter;
		auto exported = exporter.writeGltfJson(asset.get());
		REQUIRE(exported.error() == fastgltf::Error::None);
		auto exportedData = fastgltf::GltfDataString(std::move(exported.get().output));
		auto reparsed = parser.loadGltfJson(exportedData, {});
		REQUIRE(reparsed.error() == fastgltf::Error::None);
		check(reparsed.get());
	}

	SECTION("Disabled") {
		fastgltf::Parser parser;
		auto data = fastgltf::GltfDataString(json);
		auto asset = parser.loadGltfJson(data, {});
		REQUIRE(asset.error() == fastgltf::Error::None);
		const auto& channel = asset->animations[0].channels[1];
		CHECK(channel.path == fastgltf::AnimationPath::Unknown);
		CHECK(channel.pointer.empty());
		CHECK(fastgltf::validate(asset.get()) == fastgltf::Error::None);

		fastgltf::Exporter exporter;
		CHECK(exporter.writeGltfJson(asset.get()).error() == fastgltf::Error::InvalidGltf);
		CHECK(exporter.writeGltfBinary(asset.get()).error() == fastgltf::Error::InvalidGltf);
	}

	SECTION("Validation") {
		fastgltf::Parser parser(fastgltf::Extensions::KHR_animation_pointer);
		auto data = fastgltf::GltfDataString(json);
		auto asset = parser.loadGltfJson(data, {});
		REQUIRE(asset.error() == fastgltf::Error::None);
		auto& animation = asset->animations.front();
		animation.channels.erase(animation.channels.begin());
		auto& channel = animation.channels.front();

		SECTION("Undeclared extension") {
			asset->extensionsUsed.clear();
			CHECK(fastgltf::validate(asset.get()) == fastgltf::Error::InvalidGltf);
		}

		SECTION("Pointer target with a node") {
			channel.nodeIndex = 0;
			CHECK(fastgltf::validate(asset.get()) == fastgltf::Error::InvalidGltf);
		}

		SECTION("Empty pointer") {
			channel.pointer.clear();
			CHECK(fastgltf::validate(asset.get()) == fastgltf::Error::InvalidGltf);
		}

		SECTION("Only a whole node weights array can have multiple outputs per key") {
			asset->accessors[1].type = fastgltf::AccessorType::Scalar;
			asset->accessors[1].count = 4;
			channel.pointer = "/nodes/0/weights";
			CHECK(fastgltf::validate(asset.get()) == fastgltf::Error::None);
			for (auto pointer : { "/nodes/0/weights/0", "/nodes/0/translation", "/nodes/x/weights", "/nodes/00/weights", "/meshes/0/weights" }) {
				CAPTURE(pointer);
				channel.pointer = pointer;
				CHECK(fastgltf::validate(asset.get()) == fastgltf::Error::InvalidGltf);
			}
			channel.pointer = "/nodes/0/weights";
			animation.samplers.front().outputAccessor = asset->accessors.size();
			CHECK(fastgltf::validate(asset.get()) == fastgltf::Error::InvalidGltf);
		}
	}

	SECTION("Missing pointer") {
		constexpr std::string_view missing = R"({
			"asset": {"version": "2.0"},
			"accessors": [
				{"componentType": 5126, "count": 2, "type": "SCALAR"},
				{"componentType": 5126, "count": 2, "type": "VEC3"}
			],
			"animations": [{
				"samplers": [{"input": 0, "output": 1}],
				"channels": [{"sampler": 0, "target": {"path": "pointer", "extensions": {"KHR_animation_pointer": {}}}}]
			}]
		})";
		fastgltf::Parser parser(fastgltf::Extensions::KHR_animation_pointer);
		auto data = fastgltf::GltfDataString(missing);
		CHECK(parser.loadGltfJson(data, {}).error() == fastgltf::Error::InvalidGltf);
	}
}
