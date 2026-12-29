#include <algorithm>
#include <map>
#include <cstdlib>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/generators/catch_generators.hpp>

// All headers not in the root directory require this
#define GLM_ENABLE_EXPERIMENTAL 1

#include <glm/glm.hpp>
#include <glm/gtc/epsilon.hpp>

#include <simdjson.h>

#include <fastgltf/base64.hpp>
#include <fastgltf/core.hpp>
#include <fastgltf/types.hpp>
#include <fastgltf/math.hpp>

#include "gltf_path.hpp"

constexpr auto noOptions = fastgltf::Options::None;

TEST_CASE("External buffer and image loading options are independent", "[gltf-loader][loading-options]") {
	using namespace fastgltf;
	auto cubePath = sampleAssets / "Models" / "Cube" / "glTF";
	for (auto options : { Options::None, Options::LoadExternalBuffers, Options::LoadExternalImages,
			Options::LoadExternalBuffers | Options::LoadExternalImages }) {
		CAPTURE(options);
		GltfFileStream jsonData(cubePath / "Cube.gltf");
		REQUIRE(jsonData.isOpen());
		Parser parser;
		auto asset = parser.loadGltfJson(jsonData, cubePath, options);
		REQUIRE(asset.error() == Error::None);
		REQUIRE(asset->buffers.size() == 1);
		REQUIRE(asset->images.size() == 1);
		CHECK(std::holds_alternative<sources::Array>(asset->buffers[0].data)
				== hasBit(options, Options::LoadExternalBuffers));
		CHECK(std::holds_alternative<sources::URI>(asset->buffers[0].data)
				== !hasBit(options, Options::LoadExternalBuffers));
		CHECK(std::holds_alternative<sources::Array>(asset->images[0].data)
				== hasBit(options, Options::LoadExternalImages));
		CHECK(std::holds_alternative<sources::URI>(asset->images[0].data)
				== !hasBit(options, Options::LoadExternalImages));
	}
}

TEST_CASE("External loading options preserve embedded and remote image sources", "[gltf-loader][loading-options]") {
	using namespace fastgltf;
	constexpr std::string_view json = R"({
		"asset": {"version": "2.0"},
		"buffers": [
			{"byteLength": 4, "uri": "data:application/octet-stream;base64,AQIDBA=="},
			{"byteLength": 4, "uri": "https://example.invalid/buffer.bin"}
		],
		"bufferViews": [{"buffer": 0, "byteLength": 4}],
		"images": [
			{"uri": "data:image/png;base64,AQIDBA=="},
			{"bufferView": 0, "mimeType": "image/png"},
			{"uri": "https://example.invalid/image.png"}
		]
	})";

	const auto options = GENERATE(Options::None, Options::LoadExternalBuffers | Options::LoadExternalImages);
	CAPTURE(options);

	auto data = GltfDataString(json);

	Parser parser;
	std::vector<std::vector<std::byte>> allocations;
	bool customAllocations = false;

	SECTION("Default allocations") {}
	SECTION("Custom allocations") {
		customAllocations = true;
		parser.setUserPointer(&allocations);
		parser.setBufferAllocationCallback([](std::uint64_t size, void* user) -> BufferInfo {
			auto& buffers = *static_cast<std::vector<std::vector<std::byte>>*>(user);
			buffers.emplace_back(size);
			return { buffers.back().data(), buffers.size() - 1 };
		});
	}

	auto asset = parser.loadGltfJson(data, path, options);
	REQUIRE(asset.error() == Error::None);
	REQUIRE(asset->buffers.size() == 2);
	REQUIRE(asset->images.size() == 3);
	if (!customAllocations) {
		REQUIRE(allocations.empty());
		CHECK(std::get<sources::Array>(asset->buffers[0].data).bytes.size() == 4);
		CHECK(std::get<sources::Array>(asset->images[0].data).bytes.size() == 4);
	} else {
		REQUIRE(allocations.size() == 2);
		CHECK(std::get<sources::CustomBuffer>(asset->buffers[0].data).id == 0);
		CHECK(std::get<sources::CustomBuffer>(asset->images[0].data).id == 1);
		CHECK(allocations[0] == allocations[1]);
		CHECK(allocations[0][0] == std::byte{1});
	}
	CHECK(std::holds_alternative<sources::URI>(asset->buffers[1].data));
	CHECK(std::holds_alternative<sources::BufferView>(asset->images[1].data));
	CHECK(std::get<sources::BufferView>(asset->images[1].data).bufferViewIndex == 0);
	CHECK(std::holds_alternative<sources::URI>(asset->images[2].data));
}

TEST_CASE("External loading options report missing local files", "[gltf-loader][loading-options]") {
	using namespace fastgltf;
	std::string_view json;
	Options options;
	SECTION("Buffer") {
		json = R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":4,"uri":"missing.bin"}]})";
		options = Options::LoadExternalBuffers;
	}
	SECTION("Image") {
		json = R"({"asset":{"version":"2.0"},"images":[{"uri":"missing.png"}]})";
		options = Options::LoadExternalImages;
	}
	auto data = fastgltf::GltfDataString(json);
	Parser parser;
	CHECK(parser.loadGltfJson(data, path, options).error() == Error::MissingExternalFile);
	CHECK(parser.loadGltfJson(data, path, Options::None).error() == Error::None);
}

TEST_CASE("Scenes without nodes keep their indices", "[gltf-loader]") {
	// scene.nodes is optional (minItems:1), so a scene may omit it.
	constexpr std::string_view json = R"({
		"asset": {"version": "2.0"},
		"scene": 2,
		"nodes": [{}],
		"scenes": [
			{"nodes": [0]},
			{},
			{"name": "Empty"}
		]
	})";

	auto data = fastgltf::GltfDataString(json);

	fastgltf::Parser parser;
	auto asset = parser.loadGltfJson(data, {}, noOptions);
	REQUIRE(asset.has_value());

	CHECK(asset->scenes.size() == 3);
	CHECK(asset->scenes[0].nodeIndices.size() == 1);
	CHECK(asset->scenes[1].nodeIndices.empty());
	CHECK(asset->scenes[2].nodeIndices.empty());
	CHECK(asset->scenes[2].name == "Empty");
	CHECK(asset->defaultScene == 2U);
}

TEST_CASE("Component type tests", "[gltf-loader]") {
	using namespace fastgltf;

	// clang-format off
	CHECK(fastgltf::getNumComponents(AccessorType::Scalar) ==  1);
	CHECK(fastgltf::getNumComponents(AccessorType::Vec2)   ==  2);
	CHECK(fastgltf::getNumComponents(AccessorType::Vec3)   ==  3);
	CHECK(fastgltf::getNumComponents(AccessorType::Vec4)   ==  4);
	CHECK(fastgltf::getNumComponents(AccessorType::Mat2)   ==  4);
	CHECK(fastgltf::getNumComponents(AccessorType::Mat3)   ==  9);
	CHECK(fastgltf::getNumComponents(AccessorType::Mat4)   == 16);

	CHECK(fastgltf::getComponentBitSize(ComponentType::Byte)          ==  8);
	CHECK(fastgltf::getComponentBitSize(ComponentType::UnsignedByte)  ==  8);
	CHECK(fastgltf::getComponentBitSize(ComponentType::Short)         == 16);
	CHECK(fastgltf::getComponentBitSize(ComponentType::UnsignedShort) == 16);
	CHECK(fastgltf::getComponentBitSize(ComponentType::HalfFloat)     == 16);
	CHECK(fastgltf::getComponentBitSize(ComponentType::UnsignedInt)   == 32);
	CHECK(fastgltf::getComponentBitSize(ComponentType::Int)           == 32);
	CHECK(fastgltf::getComponentBitSize(ComponentType::Float)         == 32);
	CHECK(fastgltf::getComponentBitSize(ComponentType::Double)        == 64);
	CHECK(fastgltf::getComponentBitSize(ComponentType::Int64)         == 64);
	CHECK(fastgltf::getComponentBitSize(ComponentType::UnsignedInt64) == 64);
	CHECK(fastgltf::getComponentBitSize(ComponentType::Invalid)       ==  0);

	CHECK(fastgltf::getElementByteSize(AccessorType::Scalar, ComponentType::Byte)  == 1);
	CHECK(fastgltf::getElementByteSize(AccessorType::Vec4,   ComponentType::Byte)  == 4);
	CHECK(fastgltf::getElementByteSize(AccessorType::Vec4,   ComponentType::Short) == 8);

	CHECK(fastgltf::getGLComponentType(ComponentType::Byte)          == 5120);
	CHECK(fastgltf::getGLComponentType(ComponentType::UnsignedByte)  == 5121);
	CHECK(fastgltf::getGLComponentType(ComponentType::Short)         == 5122);
	CHECK(fastgltf::getGLComponentType(ComponentType::UnsignedShort) == 5123);
	CHECK(fastgltf::getGLComponentType(ComponentType::Int)           == 5124);
	CHECK(fastgltf::getGLComponentType(ComponentType::UnsignedInt)   == 5125);
	CHECK(fastgltf::getGLComponentType(ComponentType::Float)         == 5126);
	CHECK(fastgltf::getGLComponentType(ComponentType::Double)        == 5130);
	CHECK(fastgltf::getGLComponentType(ComponentType::HalfFloat)     == 5131);
	CHECK(fastgltf::getGLComponentType(ComponentType::Int64)         == 5134);
	CHECK(fastgltf::getGLComponentType(ComponentType::UnsignedInt64) == 5135);
	CHECK(fastgltf::getGLComponentType(ComponentType::Invalid)       == 0);

	CHECK(internal::getComponentType(5000) == ComponentType::Invalid);
	CHECK(internal::getComponentType(5120) == ComponentType::Byte);
	CHECK(internal::getComponentType(5121) == ComponentType::UnsignedByte);
	CHECK(internal::getComponentType(5122) == ComponentType::Short);
	CHECK(internal::getComponentType(5123) == ComponentType::UnsignedShort);
	CHECK(internal::getComponentType(5125) == ComponentType::UnsignedInt);
	CHECK(internal::getComponentType(5126) == ComponentType::Float);
	CHECK(internal::getComponentType(5130) == ComponentType::Double);
	CHECK(internal::getComponentType(5131) == ComponentType::HalfFloat);
	CHECK(internal::getComponentType(5134) == ComponentType::Int64);
	CHECK(internal::getComponentType(5135) == ComponentType::UnsignedInt64);
	CHECK(internal::getComponentType(5200) == ComponentType::Invalid);
	// clang-format on
}

TEST_CASE("string<->enum conversion functions", "[gltf-loader]") {
	using namespace fastgltf;
	SECTION("Accessor type") {
		REQUIRE(internal::getAccessorTypeName(AccessorType::Scalar) == "SCALAR");
		REQUIRE(internal::getAccessorTypeName(AccessorType::Vec2) == "VEC2");
		REQUIRE(internal::getAccessorTypeName(AccessorType::Vec3) == "VEC3");
		REQUIRE(internal::getAccessorTypeName(AccessorType::Vec4) == "VEC4");
		REQUIRE(internal::getAccessorTypeName(AccessorType::Mat2) == "MAT2");
		REQUIRE(internal::getAccessorTypeName(AccessorType::Mat3) == "MAT3");
		REQUIRE(internal::getAccessorTypeName(AccessorType::Mat4) == "MAT4");
	}
	SECTION("Mime type") {
		REQUIRE(internal::getMimeTypeString(MimeType::JPEG) == internal::mimeTypeJpeg);
		REQUIRE(internal::getMimeTypeString(MimeType::PNG) == internal::mimeTypePng);
		REQUIRE(internal::getMimeTypeString(MimeType::KTX2) == internal::mimeTypeKtx);
		REQUIRE(internal::getMimeTypeString(MimeType::DDS) == internal::mimeTypeDds);
		REQUIRE(internal::getMimeTypeString(MimeType::GltfBuffer) == internal::mimeTypeGltfBuffer);
		REQUIRE(internal::getMimeTypeString(MimeType::OctetStream) == internal::mimeTypeOctetStream);
		REQUIRE(internal::getMimeTypeString(MimeType::WEBP) == internal::mimeTypeWebp);
		REQUIRE(internal::getMimeTypeString(MimeType::AVIF) == internal::mimeTypeAvif);
		REQUIRE(internal::getMimeTypeString(MimeType::None) == "");

		REQUIRE(internal::getMimeTypeFromString(internal::mimeTypeJpeg) == MimeType::JPEG);
		REQUIRE(internal::getMimeTypeFromString(internal::mimeTypePng) == MimeType::PNG);
		REQUIRE(internal::getMimeTypeFromString(internal::mimeTypeKtx) == MimeType::KTX2);
		REQUIRE(internal::getMimeTypeFromString(internal::mimeTypeDds) == MimeType::DDS);
		REQUIRE(internal::getMimeTypeFromString(internal::mimeTypeGltfBuffer) == MimeType::GltfBuffer);
		REQUIRE(internal::getMimeTypeFromString(internal::mimeTypeOctetStream) == MimeType::OctetStream);
		REQUIRE(internal::getMimeTypeFromString(internal::mimeTypeWebp) == MimeType::WEBP);
		REQUIRE(internal::getMimeTypeFromString(internal::mimeTypeAvif) == MimeType::AVIF);
		REQUIRE(internal::getMimeTypeFromString("") == MimeType::None);
	}
	SECTION("Combine modes") {
		REQUIRE(internal::getFrictionCombineName(CombineMode::Average) == "average");
		REQUIRE(internal::getFrictionCombineName(CombineMode::Minimum) == "minimum");
		REQUIRE(internal::getFrictionCombineName(CombineMode::Maximum) == "maximum");
		REQUIRE(internal::getFrictionCombineName(CombineMode::Multiply) == "multiply");
	}
}

TEST_CASE("Test extension stringification", "[gltf-loader]") {
	auto stringified = stringifyExtension(fastgltf::Extensions::EXT_meshopt_compression);
	REQUIRE(stringified == fastgltf::extensions::EXT_meshopt_compression);

	stringified = stringifyExtension(fastgltf::Extensions::EXT_meshopt_compression | fastgltf::Extensions::EXT_texture_webp);
	REQUIRE(stringified == fastgltf::extensions::EXT_meshopt_compression);

	auto list = stringifyExtensionBits(fastgltf::Extensions::EXT_meshopt_compression | fastgltf::Extensions::EXT_texture_webp);
	REQUIRE(list.size() == 2);
	REQUIRE(list[0] == fastgltf::extensions::EXT_meshopt_compression);
	REQUIRE(list[1] == fastgltf::extensions::EXT_texture_webp);
}

TEST_CASE("Test if glTF type detection works", "[gltf-loader]") {
	fastgltf::Parser parser;

	SECTION("glTF") {
		auto gltfPath = sampleAssets / "Models" / "ABeautifulGame" / "glTF";
		REQUIRE(std::filesystem::exists(gltfPath));
		fastgltf::GltfFileStream jsonData(gltfPath / "ABeautifulGame.gltf");
		REQUIRE(jsonData.isOpen());

		REQUIRE(fastgltf::determineGltfFileType(jsonData) == fastgltf::GltfType::glTF);

		auto model = parser.loadGltfJson(jsonData, gltfPath);
		REQUIRE(model.error() == fastgltf::Error::None);
		REQUIRE(model.get_if() != nullptr);
		REQUIRE(fastgltf::validate(model.get()) == fastgltf::Error::None);
	}

	SECTION("GLB") {
		auto glbPath = sampleAssets / "Models" / "BoomBox" / "glTF-Binary";
		REQUIRE(std::filesystem::exists(glbPath));
		fastgltf::GltfFileStream jsonData(glbPath / "BoomBox.glb");
		REQUIRE(jsonData.isOpen());

		REQUIRE(fastgltf::determineGltfFileType(jsonData) == fastgltf::GltfType::GLB);

		auto model = parser.loadGltfBinary(jsonData, glbPath);
		REQUIRE(model.error() == fastgltf::Error::None);
		REQUIRE(model.get_if() != nullptr);
	}

	SECTION("Invalid") {
		auto fakePath = path / "base64.txt"; // Random file in the test directory that's not a glTF file.
		REQUIRE(std::filesystem::exists(fakePath));
		fastgltf::GltfFileStream jsonData(fakePath);
		REQUIRE(jsonData.isOpen());

		REQUIRE(fastgltf::determineGltfFileType(jsonData) == fastgltf::GltfType::Invalid);
	}
}

TEST_CASE("Loading some basic glTF", "[gltf-loader]") {
	fastgltf::Parser parser;
	SECTION("Loading basic invalid glTF files") {
		fastgltf::GltfFileStream jsonData(path / "empty_json.gltf");
		REQUIRE(jsonData.isOpen());

		auto emptyGltf = parser.loadGltfJson(jsonData, path);
		REQUIRE(emptyGltf.error() == fastgltf::Error::MissingField);
	}

	SECTION("Load basic glTF file") {
		fastgltf::GltfFileStream jsonData(path / "basic_gltf.gltf");
		REQUIRE(jsonData.isOpen());

		auto basicGltf = parser.loadGltfJson(jsonData, path);
		REQUIRE(basicGltf.error() == fastgltf::Error::None);
		REQUIRE(fastgltf::validate(basicGltf.get()) == fastgltf::Error::None);
	}

	SECTION("Loading basic Cube.gltf") {
		auto cubePath = sampleAssets / "Models" / "Cube" / "glTF";
		fastgltf::GltfFileStream jsonData(cubePath / "Cube.gltf");
		REQUIRE(jsonData.isOpen());

		auto cube = parser.loadGltfJson(jsonData, cubePath, noOptions, fastgltf::Category::OnlyRenderable);
		REQUIRE(cube.error() == fastgltf::Error::None);
		REQUIRE(fastgltf::validate(cube.get()) == fastgltf::Error::None);

		REQUIRE(cube->scenes.size() == 1);
		REQUIRE(cube->scenes.front().nodeIndices.size() == 1);
		REQUIRE(cube->scenes.front().nodeIndices.front() == 0);

		REQUIRE(cube->nodes.size() == 1);
		REQUIRE(cube->nodes.front().name == "Cube");
		REQUIRE(std::holds_alternative<fastgltf::TRS>(cube->nodes.front().transform));

		REQUIRE(cube->accessors.size() == 5);
		REQUIRE(cube->accessors[0].type == fastgltf::AccessorType::Scalar);
		REQUIRE(cube->accessors[0].componentType == fastgltf::ComponentType::UnsignedShort);
		REQUIRE(cube->accessors[1].type == fastgltf::AccessorType::Vec3);
		REQUIRE(cube->accessors[1].componentType == fastgltf::ComponentType::Float);

		REQUIRE(cube->bufferViews.size() == 5);
		REQUIRE(cube->buffers.size() == 1);

		REQUIRE(cube->materials.size() == 1);
		auto& material = cube->materials.front();
		REQUIRE(material.name == "Cube");
		REQUIRE(material.pbrData.baseColorTexture.has_value());
		REQUIRE(material.pbrData.baseColorTexture->textureIndex == 0);
		REQUIRE(material.pbrData.metallicFactor == 0.);
		REQUIRE(material.pbrData.roughnessFactor == fastgltf::num(0.079));
		REQUIRE(!material.normalTexture.has_value());
		REQUIRE(!material.emissiveTexture.has_value());
		REQUIRE(!material.occlusionTexture.has_value());
	}

	SECTION("Loading basic Box.gltf") {
		auto boxPath = sampleAssets / "Models" / "Box" / "glTF";
		fastgltf::GltfFileStream jsonData(boxPath / "Box.gltf");
		REQUIRE(jsonData.isOpen());

		auto box = parser.loadGltfJson(jsonData, boxPath, noOptions, fastgltf::Category::OnlyRenderable);
		REQUIRE(box.error() == fastgltf::Error::None);
		REQUIRE(fastgltf::validate(box.get()) == fastgltf::Error::None);

		REQUIRE(box->defaultScene.has_value());
		REQUIRE(box->defaultScene.value() == 0);

		REQUIRE(box->nodes.size() == 2);
		REQUIRE(box->nodes[0].children.size() == 1);
		REQUIRE(box->nodes[0].children[0] == 1);
		REQUIRE(box->nodes[1].children.empty());
		REQUIRE(box->nodes[1].meshIndex.has_value());
		REQUIRE(box->nodes[1].meshIndex.value() == 0);

		REQUIRE(box->materials.size() == 1);
		REQUIRE(box->materials[0].name == "Red");
		REQUIRE(box->materials[0].pbrData.baseColorFactor[3] == 1.0f);
		REQUIRE(box->materials[0].pbrData.metallicFactor == 0.0f);
	}
}


TEST_CASE("Loading glTF animation", "[gltf-loader]") {
	auto animatedCube = sampleAssets / "Models" / "AnimatedCube" / "glTF";
	fastgltf::GltfFileStream jsonData(animatedCube / "AnimatedCube.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser;
	auto asset = parser.loadGltfJson(jsonData, animatedCube, noOptions, fastgltf::Category::OnlyAnimations);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(!asset->animations.empty());

	auto& animation = asset->animations.front();
	REQUIRE(animation.name == "animation_AnimatedCube");

	REQUIRE(!animation.channels.empty());
	REQUIRE(animation.channels.front().nodeIndex == 0U);
	REQUIRE(animation.channels.front().samplerIndex == 0);
	REQUIRE(animation.channels.front().path == fastgltf::AnimationPath::Rotation);

	REQUIRE(!animation.samplers.empty());
	REQUIRE(animation.samplers.front().interpolation == fastgltf::AnimationInterpolation::Linear);
	REQUIRE(animation.samplers.front().inputAccessor == 0);
	REQUIRE(animation.samplers.front().outputAccessor == 1);
}

TEST_CASE("Loading glTF skins", "[gltf-loader]") {
	auto simpleSkin = sampleAssets / "Models" / "SimpleSkin" / "glTF";
	fastgltf::GltfFileStream jsonData(simpleSkin / "SimpleSkin.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser;
	auto asset = parser.loadGltfJson(jsonData, simpleSkin, noOptions, fastgltf::Category::Skins | fastgltf::Category::Nodes);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(!asset->skins.empty());

	auto& skin = asset->skins.front();
	REQUIRE(skin.joints.size() == 2);
	REQUIRE(skin.joints[0] == 1);
	REQUIRE(skin.joints[1] == 2);
	REQUIRE(skin.inverseBindMatrices.has_value());
	REQUIRE(skin.inverseBindMatrices.value() == 4);

	REQUIRE(!asset->nodes.empty());

	auto& node = asset->nodes.front();
	REQUIRE(node.skinIndex.has_value());
	REQUIRE(node.skinIndex == 0U);
}

TEST_CASE("Loading glTF cameras", "[gltf-loader]") {
	auto cameras = sampleAssets / "Models" / "Cameras" / "glTF";
	fastgltf::GltfFileStream jsonData(cameras / "Cameras.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser;
	auto asset = parser.loadGltfJson(jsonData, cameras, noOptions, fastgltf::Category::Cameras);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->cameras.size() == 2);

	REQUIRE(std::holds_alternative<fastgltf::Camera::Perspective>(asset->cameras[0].camera));
	REQUIRE(std::holds_alternative<fastgltf::Camera::Orthographic>(asset->cameras[1].camera));

	const auto* pPerspective = std::get_if<fastgltf::Camera::Perspective>(&asset->cameras[0].camera);
	REQUIRE(pPerspective != nullptr);
	REQUIRE(pPerspective->aspectRatio == 1.0f);
	REQUIRE(pPerspective->yfov == 0.7f);
	REQUIRE(pPerspective->zfar == 100);
	REQUIRE(pPerspective->znear == 0.01f);

	const auto* pOrthographic = std::get_if<fastgltf::Camera::Orthographic>(&asset->cameras[1].camera);
	REQUIRE(pOrthographic != nullptr);
	REQUIRE(pOrthographic->xmag == 1.0f);
	REQUIRE(pOrthographic->ymag == 1.0f);
	REQUIRE(pOrthographic->zfar == 100);
	REQUIRE(pOrthographic->znear == 0.01f);
}

TEST_CASE("Validate models with re-used parser", "[gltf-loader]") {
	auto sponza = sampleAssets / "Models" / "Sponza" / "glTF";
	fastgltf::Parser parser;

	SECTION("Validate Sponza.gltf") {
		fastgltf::GltfFileStream jsonData(sponza / "Sponza.gltf");
		REQUIRE(jsonData.isOpen());

		auto model = parser.loadGltfJson(jsonData, sponza);
		REQUIRE(model.error() == fastgltf::Error::None);
		REQUIRE(fastgltf::validate(model.get()) == fastgltf::Error::None);
	}

	SECTION("Validate BrainStem.gltf") {
		auto brainStem = sampleAssets / "Models" / "BrainStem" / "glTF";
		fastgltf::GltfFileStream jsonData(brainStem / "BrainStem.gltf");
		REQUIRE(jsonData.isOpen());

		auto model = parser.loadGltfJson(jsonData, brainStem);
		REQUIRE(model.error() == fastgltf::Error::None);
		REQUIRE(fastgltf::validate(model.get()) == fastgltf::Error::None);
	}
}

TEST_CASE("Test allocation callbacks for embedded buffers", "[gltf-loader]") {
	auto boxPath = sampleAssets / "Models" / "Box" / "glTF-Embedded";
	fastgltf::GltfFileStream jsonData(boxPath / "Box.gltf");
	REQUIRE(jsonData.isOpen());

	std::vector<void*> allocations;

	auto mapCallback = [](uint64_t bufferSize, void* userPointer) -> fastgltf::BufferInfo {
		REQUIRE(userPointer != nullptr);
		auto* allocations = static_cast<std::vector<void*>*>(userPointer);
		allocations->emplace_back(std::malloc(bufferSize));
		return fastgltf::BufferInfo {
			allocations->back(),
			allocations->size() - 1,
		};
	};

	fastgltf::Parser parser;
	parser.setUserPointer(&allocations);
	parser.setBufferAllocationCallback(mapCallback, nullptr);
	auto asset = parser.loadGltfJson(jsonData, boxPath, noOptions, fastgltf::Category::Buffers);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(allocations.size() == 1);
	REQUIRE(asset->buffers.size() == 1);

	auto& buffer = asset->buffers.front();
	const auto* customBuffer = std::get_if<fastgltf::sources::CustomBuffer>(&buffer.data);
	REQUIRE(customBuffer != nullptr);
	REQUIRE(customBuffer->id == 0);

	for (auto& allocation : allocations) {
		REQUIRE(allocation != nullptr);
		std::free(allocation);
	}
}

TEST_CASE("Validate sparse accessor parsing", "[gltf-loader]") {
	auto simpleSparseAccessor = sampleAssets / "Models" / "SimpleSparseAccessor" / "glTF";
	fastgltf::GltfFileStream jsonData(simpleSparseAccessor / "SimpleSparseAccessor.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser;
	auto asset = parser.loadGltfJson(jsonData, simpleSparseAccessor, noOptions, fastgltf::Category::Accessors);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->accessors.size() == 2);
	REQUIRE(!asset->accessors[0].sparse.has_value());
	REQUIRE(asset->accessors[1].sparse.has_value());
	auto& sparse = asset->accessors[1].sparse.value();
	REQUIRE(sparse.count == 3);
	REQUIRE(sparse.indicesBufferView == 2);
	REQUIRE(sparse.indicesByteOffset == 0);
	REQUIRE(sparse.valuesBufferView == 3);
	REQUIRE(sparse.valuesByteOffset == 0);
	REQUIRE(sparse.indexComponentType == fastgltf::ComponentType::UnsignedShort);
}

TEST_CASE("Validate morph target parsing", "[gltf-loader]") {
	auto simpleMorph = sampleAssets / "Models" / "SimpleMorph" / "glTF";
	fastgltf::GltfFileStream jsonData(simpleMorph / "SimpleMorph.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser;
	auto asset = parser.loadGltfJson(jsonData, simpleMorph, noOptions, fastgltf::Category::Meshes);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(asset->meshes.size() == 1);
	REQUIRE(asset->meshes.front().weights.size() == 2);
	REQUIRE(asset->meshes.front().primitives.size() == 1);

	auto& primitive = asset->meshes.front().primitives.front();

	auto position = primitive.findAttribute("POSITION");
	REQUIRE(position != primitive.attributes.end());
	REQUIRE(position->name == "POSITION");
	REQUIRE(position->accessorIndex == 1);

	REQUIRE(primitive.targets.size() == 2);

	auto positionTarget0 = primitive.findTargetAttribute(0, "POSITION");
	REQUIRE(positionTarget0 != primitive.targets[0].end());
	REQUIRE(positionTarget0->name == "POSITION");
	REQUIRE(positionTarget0->accessorIndex == 2);

	auto positionTarget1 = primitive.findTargetAttribute(1, "POSITION");
	REQUIRE(positionTarget1 != primitive.targets[1].end());
	REQUIRE(positionTarget1->name == "POSITION");
	REQUIRE(positionTarget1->accessorIndex == 3);
}

TEST_CASE("Test accessors min/max", "[gltf-loader]") {
	auto lightsLamp = sampleAssets / "Models" / "LightsPunctualLamp" / "glTF";
	fastgltf::GltfFileStream jsonData(lightsLamp / "LightsPunctualLamp.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_lights_punctual);
	auto asset = parser.loadGltfJson(jsonData, lightsLamp, noOptions, fastgltf::Category::Accessors);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(std::find_if(asset->extensionsUsed.begin(), asset->extensionsUsed.end(), [](auto& string) {
		return string == fastgltf::extensions::KHR_lights_punctual;
	}) != asset->extensionsUsed.end());

	REQUIRE(asset->accessors.size() == 15);
	auto& accessors = asset->accessors;

	{
		auto& firstAccessor = accessors[0];
		const auto& max = firstAccessor.max;
		const auto& min = firstAccessor.min;
		REQUIRE(max.has_value());
		REQUIRE(min.has_value());
		REQUIRE(max->size() == fastgltf::getNumComponents(firstAccessor.type));
		REQUIRE(max->size() == 1);
		REQUIRE(min->size() == 1);
		REQUIRE(max->isType<std::int64_t>());
		REQUIRE(min->isType<std::int64_t>());
		REQUIRE(max->get<std::int64_t>(0) == 3211);
		REQUIRE(min->get<std::int64_t>(0) == 0);
	}

	{
		auto& secondAccessor = accessors[1];
		const auto& max = secondAccessor.max;
		const auto& min = secondAccessor.min;
		REQUIRE(max.has_value());
		REQUIRE(min.has_value());
		REQUIRE(max->size() == fastgltf::getNumComponents(secondAccessor.type));
		REQUIRE(max->size() == 3);
		REQUIRE(min->size() == 3);

		REQUIRE(max->isType<double>());
		REQUIRE(min->isType<double>());

		REQUIRE(max->get<double>(0) == Catch::Approx(0.81497824192047119));
		REQUIRE(max->get<double>(1) == Catch::Approx(1.8746249675750732));
		REQUIRE(max->get<double>(2) == Catch::Approx(0.32295516133308411));

		REQUIRE(min->get<double>(0) == Catch::Approx(-0.12269512563943863));
		REQUIRE(min->get<double>(1) == Catch::Approx(0.013025385327637196));
		REQUIRE(min->get<double>(2) == Catch::Approx(-0.32393229007720947));
	}

	{
		auto& fifthAccessor = accessors[4];
		const auto& max = fifthAccessor.max;
		const auto& min = fifthAccessor.min;
		REQUIRE(max.has_value());
		REQUIRE(min.has_value());
		REQUIRE(max->size() == fastgltf::getNumComponents(fifthAccessor.type));
		REQUIRE(max->size() == 4);
		REQUIRE(min->size() == 4);
		REQUIRE(max->isType<double>());
		REQUIRE(min->isType<double>());

		REQUIRE(max->get<double>(3) == 1.0);
	}
}

TEST_CASE("Test unicode characters", "[gltf-loader]") {
	auto unicodePath = sampleAssets / "Models" / std::filesystem::path(u8"Unicode❤♻Test") / "glTF";
	fastgltf::GltfFileStream jsonData(unicodePath / std::filesystem::path(u8"Unicode❤♻Test.gltf"));
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser;
	auto asset = parser.loadGltfJson(jsonData, unicodePath);
	REQUIRE(asset.error() == fastgltf::Error::None);
	REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

	REQUIRE(!asset->materials.empty());
	REQUIRE(asset->materials[0].name == "Unicode❤♻Material");

	REQUIRE(!asset->buffers.empty());
	auto bufferUri = std::get<fastgltf::sources::URI>(asset->buffers[0].data);
	REQUIRE(bufferUri.uri->path() == "Unicode❤♻Binary.bin");
	REQUIRE(bufferUri.uri->fspath() == std::filesystem::path{ u8"Unicode❤♻Binary.bin" });
}

TEST_CASE("Test extras callback", "[gltf-loader]") {
	auto materialVariants = sampleAssets / "Models" / "MaterialsVariantsShoe" / "glTF";
	std::vector<std::string> nodeNames;

	// lambda callback to parse the glTF JSON from the jsonData buffer
	auto parseJson = [&](fastgltf::GltfDataGetter& data) {
		auto extrasCallback = [](std::string_view extras, std::size_t objectIndex, fastgltf::Category category,
								 void *userPointer) {
			if (category != fastgltf::Category::Nodes)
				return;
			auto *nodeNames = static_cast<std::vector<std::string> *>(userPointer);
			nodeNames->resize(fastgltf::max(nodeNames->size(), objectIndex + 1));

			simdjson::ondemand::parser parser;
			simdjson::padded_string json(extras);

			simdjson::ondemand::document document;
			std::string_view nodeName;
			if (parser.iterate(json).get(document) == simdjson::SUCCESS &&
				document["name"].get_string().get(nodeName) == simdjson::SUCCESS) {

				(*nodeNames)[objectIndex] = std::string(nodeName);
			}
		};

		fastgltf::Parser parser;
		parser.setExtrasParseCallback(extrasCallback);
		parser.setUserPointer(&nodeNames);
		return parser.loadGltfJson(data, materialVariants);
	};

	// The asset has to be reused for exporting in the next section.
	fastgltf::GltfFileStream jsonData(materialVariants / "MaterialsVariantsShoe.gltf");
	REQUIRE(jsonData.isOpen());
	auto asset = parseJson(jsonData);
	SECTION("Validate node names from extras") {
		REQUIRE(asset.error() == fastgltf::Error::None);
		REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);

		REQUIRE(nodeNames.size() == 3);
		REQUIRE(nodeNames.size() == asset->nodes.size());

		REQUIRE(nodeNames[0] == "Shoe");
		REQUIRE(nodeNames[1] == "g Shoe");
		REQUIRE(nodeNames[2] == "Shoe.obj");
	}

	SECTION("Re-export asset") {
		REQUIRE(asset.error() == fastgltf::Error::None);

		auto extrasWriteCallback = [](std::size_t objectIndex, fastgltf::Category category,
									  void *userPointer) -> std::optional<std::string> {
			if (category != fastgltf::Category::Nodes)
				return std::nullopt;

			auto *nodeNames = static_cast<std::vector<std::string> *>(userPointer);
			if (objectIndex >= nodeNames->size())
				return std::nullopt; // TODO: Error?
			return {std::string(R"({"name":")") + (*nodeNames)[objectIndex] + "\"}"};
		};
		fastgltf::Exporter exporter;
		exporter.setUserPointer(&nodeNames);
		exporter.setExtrasWriteCallback(extrasWriteCallback);
		auto json = exporter.writeGltfJson(asset.get());
		REQUIRE(json.error() == fastgltf::Error::None);

		// Update the data buffer
		auto& string = json.get().output;
		auto reexportedJson = fastgltf::GltfDataString(std::move(string));

		nodeNames.clear();
		auto reparsed = parseJson(reexportedJson);
		REQUIRE(reparsed.error() == fastgltf::Error::None);
		REQUIRE(fastgltf::validate(reparsed.get()) == fastgltf::Error::None);

		REQUIRE(nodeNames.size() == 3);
		REQUIRE(nodeNames[0] == "Shoe");
		REQUIRE(nodeNames[1] == "g Shoe");
		REQUIRE(nodeNames[2] == "Shoe.obj");
	}
}

TEST_CASE("Test extras callback for lights", "[gltf-loader]") {
	constexpr std::string_view json = R"({
		"asset": {"version": "2.0"},
		"extensionsUsed": ["KHR_lights_punctual", "EXT_lights_image_based"],
		"images": [{"uri": "0.png"}],
		"extensions": {
			"KHR_lights_punctual": {"lights": [
				{"type": "point"},
				{"type": "directional", "extras": {"id": "sun"}}
			]},
			"EXT_lights_image_based": {"lights": [
				{"specularImageSize": 1, "specularImages": [[0, 0, 0, 0, 0, 0]],
				 "irradianceCoefficients": [[0, 0, 0], [0, 0, 0], [0, 0, 0], [0, 0, 0], [0, 0, 0], [0, 0, 0], [0, 0, 0], [0, 0, 0], [0, 0, 0]],
				 "extras": {"id": "sky"}}
			]}
		}
	})";

	using Extras = std::map<std::pair<fastgltf::Category, std::size_t>, std::string>;
	auto parseJson = [](fastgltf::GltfDataGetter& data, Extras& extras) {
		fastgltf::Parser parser(fastgltf::Extensions::KHR_lights_punctual | fastgltf::Extensions::EXT_lights_image_based);
		parser.setExtrasParseCallback([](std::string_view json, std::size_t objectIndex, fastgltf::Category category, void* user) {
			static_cast<Extras*>(user)->emplace(std::pair{category, objectIndex}, std::string(json));
		});
		parser.setUserPointer(&extras);
		return parser.loadGltfJson(data, {});
	};
	const Extras expected {
		{{fastgltf::Category::Lights, 1}, R"({"id": "sun"})"},
		{{fastgltf::Category::ImageBasedLights, 0}, R"({"id": "sky"})"},
	};

	auto data = fastgltf::GltfDataString(json);
	Extras extras;
	auto asset = parseJson(data, extras);
	REQUIRE(asset.error() == fastgltf::Error::None);
	CHECK(extras == expected);

	fastgltf::Exporter exporter;
	exporter.setUserPointer(&extras);
	exporter.setExtrasWriteCallback([](std::size_t objectIndex, fastgltf::Category category, void* user) -> std::optional<std::string> {
		const auto& extras = *static_cast<Extras*>(user);
		if (const auto it = extras.find({category, objectIndex}); it != extras.end())
			return it->second;
		return std::nullopt;
	});
	auto exported = exporter.writeGltfJson(asset.get());
	REQUIRE(exported.error() == fastgltf::Error::None);

	auto exportedData = fastgltf::GltfDataString(std::move(exported.get().output));
	Extras reparsedExtras;
	auto reparsed = parseJson(exportedData, reparsedExtras);
	REQUIRE(reparsed.error() == fastgltf::Error::None);
	CHECK(reparsedExtras == expected);
}

#if defined(FASTGLTF_HAS_MEMORY_MAPPED_FILE)
TEST_CASE("Test glTF file loading", "[gltf-loader]") {
	SECTION("Mapped files") {
		auto cubePath = sampleAssets / "Models" / "Cube" / "glTF";
		auto mappedFile = fastgltf::MappedGltfFile::FromPath(cubePath / "Cube.gltf");
		REQUIRE(mappedFile.error() == fastgltf::Error::None);

		REQUIRE(fastgltf::determineGltfFileType(mappedFile.get()) == fastgltf::GltfType::glTF);

		fastgltf::Parser parser;
		auto asset = parser.loadGltfJson(mappedFile.get(), cubePath);
		REQUIRE(asset.error() == fastgltf::Error::None);
		REQUIRE(fastgltf::validate(asset.get()) == fastgltf::Error::None);
	}

	SECTION("Mapped file ending just before a page boundary") {
		// 65535 bytes end one byte before a 4 KiB, 16 KiB, or 64 KiB page boundary. The JSON
		// parser reads past the last string, so the mapping must provide the padding.
		std::string json = R"({"asset":{"version":"2.0","generator":")";
		const std::string tail = R"("}})";
		const std::size_t fileSize = 65535;
		const std::size_t generatorSize = fileSize - json.size() - tail.size();
		json.append(generatorSize, 'x');
		json += tail;
		REQUIRE(json.size() == fileSize);

		const auto path = std::filesystem::temp_directory_path() / "fastgltf_page_boundary.gltf";
		{
			std::ofstream file(path, std::ios::binary);
			file.write(json.data(), static_cast<std::streamsize>(json.size()));
		}

		{
			auto mappedFile = fastgltf::MappedGltfFile::FromPath(path);
			REQUIRE(mappedFile.error() == fastgltf::Error::None);

			fastgltf::Parser parser;
			auto asset = parser.loadGltfJson(mappedFile.get(), path.parent_path());
			REQUIRE(asset.error() == fastgltf::Error::None);
			REQUIRE(asset->assetInfo.generator.size() == generatorSize);
		}
		std::filesystem::remove(path);
	}
}
#endif

TEST_CASE("Integer accessor bounds with really big/small floats", "[gltf-loader]") {
	using namespace fastgltf;
	const auto bound = GENERATE("9223372036854775808.0", "-1.2e31", "1e300");
	constexpr std::string_view json_base = R"(
		{"asset":{"version":"2.0"},"accessors":[{"componentType":5125,"count":1,"type":"SCALAR","min":[0],"max":[
	)";
	const auto json = std::string(json_base) + bound + "]}]}";

	auto data = fastgltf::GltfDataString(json);
    CHECK(Parser().loadGltfJson(data, {}).error() == Error::InvalidGltf);
}

TEST_CASE("Reject out of bounds material variant indices", "[gltf-loader]") {
	using namespace fastgltf;
	const auto index = GENERATE(as<std::string>{}, "0", "1", "18446744073709551615");
	constexpr std::string_view json_base = R"({
		"asset": {"version":"2.0"},
		"meshes": [{
			"primitives": [{
				"attributes": {},
				"extensions": {
					"KHR_materials_variants": {
						"mappings": [{
							"material": 0,
							"variants": [
	)";
	const auto json = std::string(json_base) + index + "]}]}}}]}]}";

	auto data = fastgltf::GltfDataString(json);
	const auto asset = Parser(Extensions::KHR_materials_variants)
		.loadGltfJson(data, {});
	REQUIRE(!asset.has_error());
	CHECK(validate(asset.get()) == Error::InvalidGltf);
}

TEST_CASE("Reject missing primitives array", "[gltf-loader]") {
	using namespace fastgltf;
	std::string json = R"({
		"asset": {"version":"2.0"},
		"meshes": [{)";

	constexpr std::string_view valid_primitive = R"("primitives":[{"attributes":{}}])";
	const auto primitive_json = GENERATE_REF(as<std::string>{}, "", R"("primitives":[])", valid_primitive);
	json += primitive_json;

	json += R"(
		}]
	})";

	CAPTURE(primitive_json);
	auto data = fastgltf::GltfDataString(json);

	const auto expected_err = primitive_json == valid_primitive ? Error::None : Error::InvalidGltf;
	CHECK(Parser().loadGltfJson(data, {}).error() == expected_err);
}

TEST_CASE("Reject empty linearAxes/angularAxes", "[gltf-loader]") {
	using namespace fastgltf;
	std::string json = R"({
		"asset": {"version":"2.0"},
		"extensionsUsed": ["KHR_physics_rigid_bodies"],
		"extensions": {
			"KHR_physics_rigid_bodies": {
				"physicsJoints": [{
					"limits":[{
						"linearAxes":[)";

	const auto axes_json = GENERATE(as<std::string>{}, "", "0", "1", "0,1", "3", "0,1,2,3");
	json += axes_json;

	json += R"(
						]
					}]
				}]
			}
		}
	})";

	CAPTURE(axes_json);
	auto data = fastgltf::GltfDataString(json);

	const auto expected_err = axes_json.empty() || axes_json == "3" || axes_json == "0,1,2,3"
		? Error::InvalidGltf : Error::None;
	CHECK(Parser(Extensions::KHR_physics_rigid_bodies).loadGltfJson(data, {}).error() == expected_err);
}

TEST_CASE("Detect inf/NaN values in node transforms", "[gltf-loader]") {
	using namespace fastgltf;
	Asset asset;
	Error expected;

	SECTION("Usual vector") {
		asset.nodes = { Node { .transform = TRS {
			.scale = math::nvec3(0.5f, 1.f, 1.f),
		} } };
		expected = Error::None;
	}
	SECTION("Infinity") {
		asset.nodes = { Node { .transform = TRS {
			.scale = math::nvec3(0.f, 1.f, std::numeric_limits<float>::infinity()),
		} } };
		expected = Error::InvalidGltf;
	}
	SECTION("Signaling NaN") {
		asset.nodes = { Node { .transform = TRS {
			.scale = math::nvec3(0.f, std::numeric_limits<float>::signaling_NaN(), 1.f),
		} } };
		expected = Error::InvalidGltf;
	}
	SECTION("Quiet NaN") {
		asset.nodes = { Node { .transform = TRS {
			.scale = math::nvec3(0.f, std::numeric_limits<float>::quiet_NaN(), 1.f),
		} } };
		expected = Error::InvalidGltf;
	}

	CHECK(validate(asset) == expected);
}

TEST_CASE("Validate POSITION component types", "[gltf-loader]") {
	using namespace fastgltf;
	std::string_view componentType;
	std::string_view extension;
	Error expected;

	SECTION("Float") {
		componentType = "5126";
		expected = Error::None;
	}
	SECTION("Half float without extension") {
		componentType = "5131";
		expected = Error::InvalidGltf;
	}
	SECTION("Half float with KHR_accessor_float16") {
		componentType = "5131";
		extension = R"("KHR_accessor_float16")";
		expected = Error::None;
	}
	SECTION("Double") {
		componentType = "5130";
		expected = Error::InvalidGltf;
	}
	SECTION("Short without quantization") {
		componentType = "5122";
		expected = Error::InvalidGltf;
	}
	SECTION("Short with KHR_mesh_quantization") {
		componentType = "5122";
		extension = R"("KHR_mesh_quantization")";
		expected = Error::None;
	}
	SECTION("Unsigned 64-bit integer with KHR_mesh_quantization") {
		componentType = "5135";
		extension = R"("KHR_mesh_quantization")";
		expected = Error::InvalidGltf;
	}

	const std::string json =
		R"({"asset":{"version":"2.0"},"extensionsUsed":[)" + std::string(extension) + "],"
		R"("extensionsRequired":[)" + std::string(extension) + "],"
		R"("accessors":[{"componentType":)" + std::string(componentType) + R"(,"count":1,"type":"VEC3","min":[0,0,0],"max":[1,1,1]}],)" +
		R"("meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}]})";
	CAPTURE(json);

	auto data = fastgltf::GltfDataString(json);
	auto asset = Parser(Extensions::KHR_accessor_float16 | Extensions::KHR_accessor_float64 | Extensions::KHR_mesh_quantization)
		.loadGltfJson(data, {});
	REQUIRE(asset.error() == Error::None);
	CHECK(validate(asset.get()) == expected);
}

TEST_CASE("Error on duplicated keys", "[gltf-loader]") {
	constexpr std::string_view json = R"({"asset":{"version":"2.0"}, "nodes":[], "nodes":[]})";
	CAPTURE(json);
	auto data = fastgltf::GltfDataString(json);
	auto asset = fastgltf::Parser().loadGltfJson(data, {});
	CHECK(asset.has_error());
	CHECK(asset.error() != fastgltf::Error::None);
}

TEST_CASE("Reject glTFs with invalid enum values", "[gltf-loader][optional-tests]") {
	const auto json = GENERATE(as<std::string>(),
		R"({"asset":{"version":"2.0"},"bufferViews":[{"buffer":0,"byteLength":7,"target":3439999999999999}]})",
		R"({"asset":{"version":"2.0"},"samplers":[{"magFilter":0}]})",
		R"({"asset":{"version":"2.0"},"samplers":[{"minFilter":0}]})",
		R"({"asset":{"version":"2.0"},"samplers":[{"wrapS":0}]})",
		R"({"asset":{"version":"2.0"},"samplers":[{"wrapT":0}]})",
		// this used to wrap in the static_cast<PrimitiveType> to Points
		R"({"asset":{"version":"2.0"},"meshes":[{"primitives":[{"attributes":{},"mode":256}]}]})"
	);

	CAPTURE(json);
	auto data = fastgltf::GltfDataString(std::move(json));

	auto asset = fastgltf::Parser().loadGltfJson(data, {});
	REQUIRE(asset.has_error());
	CHECK(asset.error() == fastgltf::Error::InvalidGltf);
}

TEST_CASE("Validate sparse accessor bounds and indices", "[gltf-loader]") {
	using namespace fastgltf;

	Asset asset;
	{
		// Bytes [0, 4): strictly ascending uint16_t indices {0, 2}. Bytes [4, 12): two float values.
		std::vector<std::byte> bytes(12, std::byte { 0 });
		bytes[2] = std::byte { 2 };
		asset.buffers.push_back(Buffer {
			.byteLength = bytes.size(),
			.data = sources::Vector { .bytes = std::move(bytes) },
		});
	}
	asset.bufferViews.push_back(BufferView {
		.bufferIndex = 0,
		.byteOffset = 0,
		.byteLength = 4,
	});
	asset.bufferViews.push_back(BufferView {
		.bufferIndex = 0,
		.byteOffset = 4,
		.byteLength = 8,
	});
	asset.accessors.push_back(Accessor {
		.count = 4,
		.type = AccessorType::Scalar,
		.componentType = ComponentType::Float,
		.sparse = SparseAccessor {
			.count = 2,
			.indicesBufferView = 0,
			.indicesByteOffset = 0,
			.valuesBufferView = 1,
			.valuesByteOffset = 0,
			.indexComponentType = ComponentType::UnsignedShort,
		},
	});
	auto& bytes = std::get<sources::Vector>(asset.buffers[0].data).bytes;

	SECTION("Valid sparse accessor") {
		CHECK(validateAccessorBounds(asset, asset.accessors[0]) == Error::None);
		CHECK(validate(asset) == Error::None);
	}
	SECTION("Zero sparse count") {
		asset.accessors[0].sparse->count = 0;
		CHECK(validateAccessorBounds(asset, asset.accessors[0]) == Error::InvalidGltf);
	}
	SECTION("Sparse count exceeds accessor count") {
		asset.accessors[0].sparse->count = 5;
		CHECK(validateAccessorBounds(asset, asset.accessors[0]) == Error::InvalidGltf);
	}
	SECTION("Invalid sparse index component types") {
		const auto type = GENERATE(
			ComponentType::Byte,
			ComponentType::Short,
			ComponentType::Int,
			ComponentType::Int64,
			ComponentType::UnsignedInt64,
			ComponentType::HalfFloat,
			ComponentType::Float,
			ComponentType::Double);
		asset.accessors[0].sparse->indexComponentType = type;
		CHECK(validateAccessorBounds(asset, asset.accessors[0]) == Error::InvalidGltf);
	}
	SECTION("Short backing buffer for sparse view") {
		bytes.resize(2);
		CHECK(validateAccessorBounds(asset, asset.accessors[0]) == Error::InvalidGltf);
	}
	SECTION("Sparse view too short for sparse count") {
		// Halving either view leaves room for only one of the two sparse entries.
		const auto view = GENERATE(as<std::size_t> {}, 0, 1);
		CAPTURE(view);
		asset.bufferViews[view].byteLength /= 2;
		CHECK(validateAccessorBounds(asset, asset.accessors[0]) == Error::InvalidGltf);
	}
	SECTION("Sparse view with byteStride or target") {
		const auto view = GENERATE(as<std::size_t> {}, 0, 1);
		const auto setStride = GENERATE(true, false);
		CAPTURE(view, setStride);
		if (setStride)
			asset.bufferViews[view].byteStride = 4;
		else
			asset.bufferViews[view].target = BufferTarget::ArrayBuffer;
		CHECK(validateAccessorBounds(asset, asset.accessors[0]) == Error::InvalidGltf);
	}
	SECTION("Misaligned sparse indices byteOffset") {
		// Indices read from offset 1 are {0, 2}: in range and ascending, so only alignment fails.
		bytes[2] = std::byte { 0 };
		bytes[3] = std::byte { 2 };
		asset.bufferViews[0].byteLength = 5;
		asset.accessors[0].sparse->indicesByteOffset = 1;
		CHECK(validateAccessorBounds(asset, asset.accessors[0]) == Error::None);
		CHECK(validate(asset) == Error::InvalidGltf);
	}
	SECTION("Unsorted or duplicate sparse indices") {
		// Duplicates have to be rejected too: indices must be strictly ascending.
		const auto [first, second] = GENERATE(table<int, int>({ { 2, 1 }, { 2, 2 } }));
		CAPTURE(first, second);
		bytes[0] = static_cast<std::byte>(first);
		bytes[2] = static_cast<std::byte>(second);
		CHECK(validateAccessorBounds(asset, asset.accessors[0]) == Error::None);
		CHECK(validate(asset) == Error::InvalidGltf);
	}
	SECTION("Out-of-range sparse index") {
		bytes[2] = std::byte { 4 };
		CHECK(validateAccessorBounds(asset, asset.accessors[0]) == Error::None);
		CHECK(validate(asset) == Error::InvalidGltf);
	}
}

TEST_CASE("Reject buffers shorter than declared byteLength", "[gltf-loader]") {
	using namespace fastgltf;

	SECTION("Parser rejects truncated data URI buffer") {
		// "AAAA" decodes to 3 bytes, less than byteLength 4.
		constexpr std::string_view json =
			R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":4,"uri":"data:application/octet-stream;base64,AAAA"}]})";
		auto data = GltfDataString(json);
		CHECK(Parser().loadGltfJson(data, {}).error() == Error::InvalidGltf);
	}
	SECTION("Parser allows padded data URI buffer") {
		// "AAAAAAAA" decodes to 6 bytes, >= byteLength 4.
		constexpr std::string_view json =
			R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":4,"uri":"data:application/octet-stream;base64,AAAAAAAA"}]})";
		auto data = GltfDataString(json);
		CHECK(Parser().loadGltfJson(data, {}).error() == Error::None);
	}
	SECTION("validate rejects short loaded buffer") {
		Asset asset;
		asset.buffers.push_back(Buffer {
			.byteLength = 8,
			.data = sources::Vector { .bytes = std::vector<std::byte>(4) },
		});
		CHECK(validate(asset) == Error::InvalidGltf);
	}
	SECTION("validate rejects overflowing bufferView") {
		Asset asset;
		asset.buffers.push_back(Buffer {
			.byteLength = 8,
			.data = sources::Vector { .bytes = std::vector<std::byte>(8) },
		});
		// Passes before the bad view is added, so the failure below can only come from the view.
		REQUIRE(validate(asset) == Error::None);

		asset.bufferViews.push_back(BufferView {
			.bufferIndex = 0,
			.byteOffset = std::numeric_limits<std::size_t>::max(),
			.byteLength = 1,
		});
		CHECK(validate(asset) == Error::InvalidGltf);
	}
	SECTION("writeGltfBinary rejects short buffer even without ValidateAsset") {
		Asset asset;
		asset.buffers.push_back(Buffer {
			.byteLength = 64,
			.data = sources::Vector { .bytes = std::vector<std::byte>(4) },
		});
		CHECK(Exporter().writeGltfBinary(asset, ExportOptions::None).error() == Error::InvalidGltf);
	}
}

TEST_CASE("Validate node.children bounds and hierarchy", "[gltf-loader]") {
	using namespace fastgltf;

	const auto [nodes, expected] = GENERATE(table<std::string_view, Error>({
		{ R"([{"children":[1,2]},{"children":[3]},{},{}])", Error::None },                    // valid tree
		{ R"([{"children":[99]}])", Error::InvalidGltf },                                     // out-of-bounds child
		{ R"([{"children":[0]}])", Error::InvalidGltf },                                      // self cycle
		{ R"([{"children":[1]},{"children":[2]},{"children":[0]},{}])", Error::InvalidGltf }, // cycle beside a valid root
		{ R"([{"children":[2]},{"children":[2]},{}])", Error::InvalidGltf },                  // node with two parents
	}));
	CAPTURE(nodes);

	auto data = GltfDataString(std::string(R"({"asset":{"version":"2.0"},"nodes":)").append(nodes).append("}"));
	auto asset = Parser().loadGltfJson(data, {});
	REQUIRE(asset.error() == Error::None);
	CHECK(validate(asset.get()) == expected);
}

TEST_CASE("Validate extension lists and animation channel targets", "[gltf-loader]") {
	using namespace fastgltf;

	SECTION("required extension missing from extensionsUsed is rejected") {
		Asset asset;
		asset.extensionsUsed = { "KHR_materials_unlit" };
		asset.extensionsRequired = { "KHR_materials_unlit", "KHR_lights_punctual" };
		CHECK(validate(asset) == Error::InvalidGltf);
	}
	SECTION("large extension lists validate") {
		Asset asset;
		for (std::size_t i = 0; i < 20000; ++i) {
			asset.extensionsUsed.push_back("EXT_example_" + std::to_string(i));
			asset.extensionsRequired.push_back("EXT_example_" + std::to_string(i));
		}
		CHECK(validate(asset) == Error::None);
	}
	SECTION("duplicate animation channel target is rejected, distinct paths are not") {
		Asset asset;
		asset.nodes.emplace_back();
		asset.accessors.push_back(Accessor {
			.count = 1,
			.type = AccessorType::Scalar,
			.componentType = ComponentType::Float,
		});
		asset.accessors.push_back(Accessor {
			.count = 1,
			.type = AccessorType::Scalar,
			.componentType = ComponentType::Float,
		});
		Animation animation;
		animation.samplers.push_back(AnimationSampler { .inputAccessor = 0, .outputAccessor = 1 });
		animation.channels.push_back(AnimationChannel {
			.samplerIndex = 0,
			.nodeIndex = 0,
			.path = AnimationPath::Translation,
		});
		animation.channels.push_back(AnimationChannel {
			.samplerIndex = 0,
			.nodeIndex = 0,
			.path = AnimationPath::Rotation,
		});
		asset.animations.push_back(animation);
		CHECK(validate(asset) == Error::None);

		asset.animations.front().channels.push_back(AnimationChannel {
			.samplerIndex = 0,
			.nodeIndex = 0,
			.path = AnimationPath::Translation,
		});
		CHECK(validate(asset) == Error::InvalidGltf);
	}
}
