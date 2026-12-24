#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <fastgltf/core.hpp>
#include <fastgltf/tools.hpp>
#include "gltf_path.hpp"

static auto getBufferData(const fastgltf::Buffer& buffer) {
	return std::visit(fastgltf::visitor {
		[](auto&) -> const std::byte* {
			assert(false);
			return nullptr;
		},
		[&](const fastgltf::sources::Array& vec) {
			return reinterpret_cast<const std::byte*>(vec.bytes.data());
		},
		[&](const fastgltf::sources::ByteView& bv) {
			return bv.bytes.data();
		},
	}, buffer.data);
}

TEST_CASE("Test data type conversion", "[gltf-tools]") {
	// normalized int-to-float and normalized float-to-int
	for (auto i = std::numeric_limits<std::int8_t>::min(); i < std::numeric_limits<std::int8_t>::max(); ++i) {
		auto converted = fastgltf::internal::convertComponent<float>(i, true);
		REQUIRE(converted == Catch::Approx(fastgltf::max<float>(i / 127.0f, -1)));
		REQUIRE(fastgltf::internal::convertComponent<std::int8_t>(converted, true) == std::round(converted * 127.0f));
	}
	for (auto i = std::numeric_limits<std::uint8_t>::min(); i < std::numeric_limits<std::uint8_t>::max(); ++i) {
		auto converted = fastgltf::internal::convertComponent<float>(i, true);
		REQUIRE(converted == Catch::Approx(i / 255.0f));
		REQUIRE(fastgltf::internal::convertComponent<std::uint8_t>(converted, true) == std::round(converted * 255.0f));
	}
	for (auto i = std::numeric_limits<std::int16_t>::min(); i < std::numeric_limits<std::int16_t>::max(); ++i) {
		auto converted = fastgltf::internal::convertComponent<float>(i, true);
		REQUIRE(converted == Catch::Approx(fastgltf::max<float>(i / 32767.0f, -1)));
		REQUIRE(fastgltf::internal::convertComponent<std::int16_t>(converted, true) == std::round(converted * 32767.0f));
	}
	for (auto i = std::numeric_limits<std::uint16_t>::min(); i < std::numeric_limits<std::uint16_t>::max(); ++i) {
		auto converted = fastgltf::internal::convertComponent<float>(i, true);
		REQUIRE(converted == Catch::Approx(i / 65535.0f));
		REQUIRE(fastgltf::internal::convertComponent<std::uint16_t>(converted, true) == std::round(converted * 65535.0f));
	}
}

TEST_CASE("Half float deserialization", "[gltf-tools]") {
	std::uint16_t float16_value;
	float actual_value;

	// These values have been taken from
	// https://en.wikipedia.org/wiki/Half-precision_floating-point_format#Half_precision_examples
	SECTION("Zero") {
		float16_value = 0b0'00000'0000000000;
		actual_value = 0.f;
	}
	SECTION("Largest subnormal number") {
		float16_value = 0b0'00000'1111111111;
		actual_value = 0.000060975552f;
	}
	SECTION("Smallest normal number") {
		float16_value = 0b0'00001'0000000000;
		actual_value = 0.00006103515625f;
	}
	SECTION("One") {
		float16_value = 0b0'01111'0000000000;
		actual_value = 1.f;
	}
	SECTION("Largest finite number") {
		float16_value = 0b0'11110'1111111111;
		actual_value = 65504.f;
	}
	SECTION("Negative zero") {
		float16_value = 0b1'00000'0000000000;
		actual_value = -0.f;
	}
	SECTION("-2") {
		float16_value = 0b1'10000'0000000000;
		actual_value = -2.f;
	}
	SECTION("Infinity") {
		float16_value = 0b0'11111'0000000000;
		actual_value = std::numeric_limits<float>::infinity();
	}
	SECTION("Negative infinity") {
		float16_value = 0b1'11111'0000000000;
		actual_value = -std::numeric_limits<float>::infinity();
	}

	CAPTURE(float16_value);
	CAPTURE(actual_value);

	auto converted = fastgltf::internal::getAccessorComponentAt<float>(
		fastgltf::ComponentType::HalfFloat, fastgltf::AccessorType::Scalar,
		reinterpret_cast<const std::byte*>(&float16_value), 0);
	CHECK(converted == actual_value);

#if FASTGLTF_HAS_FLOAT16
	// Compare the _Float16 path against the generic fallback
	CHECK(std::bit_cast<_Float16>(float16_value) == actual_value);
	CHECK(static_cast<float>(std::bit_cast<_Float16>(float16_value)) == fastgltf::internal::halfToFloat(float16_value));
#endif
}

TEST_CASE("Float to half conversion", "[gltf-tools]") {
	std::array<float, 8> data {{
		0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f,
	}};

	auto vec0 = fastgltf::internal::getAccessorElementAt<fastgltf::math::vec<fastgltf::HalfFloat, 4>>(
		fastgltf::ComponentType::Float, reinterpret_cast<const std::byte*>(data.data()));
	auto vec1 = fastgltf::internal::getAccessorElementAt<fastgltf::math::vec<fastgltf::HalfFloat, 4>>(
		fastgltf::ComponentType::Float, reinterpret_cast<const std::byte*>(data.data() + 4));

	CHECK(fastgltf::math::fvec4(vec0) == fastgltf::math::fvec4(0.f, 1.f, 2.f, 3.f));
	CHECK(fastgltf::math::fvec4(vec1) == fastgltf::math::fvec4(4.f, 5.f, 6.f, 7.f));
}

TEST_CASE("binary32<->binary16 full sweep", "[gltf-tools]") {
#if FASTGLTF_HAS_FLOAT16
	SECTION("Compare against _Float16") {
		for (std::uint32_t i = 0; i <= 0xFFFF; ++i) {
			const auto half = static_cast<std::uint16_t>(i);
			CAPTURE(half);

			const float expected = static_cast<float>(std::bit_cast<_Float16>(half));
			const float actual = fastgltf::internal::halfToFloat(half);

			if (std::isnan(expected)) {
				CHECK(std::isnan(actual));
			} else {
				CHECK(std::bit_cast<std::uint32_t>(actual) == std::bit_cast<std::uint32_t>(expected));
			}
		}
	}
#endif
}

TEST_CASE("Test normalized accessor data conversion", "[gltf-tools]") {
	// copyFromAccessor has to denormalize a normalized accessor, just like iterateAccessor and getAccessorElement.
	constexpr std::array<std::int16_t, 6> components {{ 32767, 0, -32767, -32767, 16384, 32767 }};

	fastgltf::static_vector<std::byte> bytes(fastgltf::for_overwrite, sizeof(components));
	std::memcpy(bytes.data(), components.data(), sizeof(components));

	fastgltf::Buffer buffer = {};
	buffer.byteLength = sizeof(components);
	buffer.data = fastgltf::sources::Array { std::move(bytes) };

	fastgltf::BufferView bufferView = {};
	bufferView.bufferIndex = 0;
	bufferView.byteLength = sizeof(components);

	fastgltf::Accessor accessor = {};
	accessor.bufferViewIndex = 0;
	accessor.count = 2;
	accessor.type = fastgltf::AccessorType::Vec3;
	accessor.componentType = fastgltf::ComponentType::Short;
	accessor.normalized = true;

	fastgltf::Asset asset;
	asset.buffers.emplace_back(std::move(buffer));
	asset.bufferViews.emplace_back(std::move(bufferView));
	asset.accessors.emplace_back(std::move(accessor));

	auto dstCopy = std::make_unique<fastgltf::math::fvec3[]>(asset.accessors[0].count);
	fastgltf::copyFromAccessor<fastgltf::math::fvec3>(asset, asset.accessors[0], dstCopy.get());

	fastgltf::iterateAccessorWithIndex<fastgltf::math::fvec3>(asset, asset.accessors[0], [&](fastgltf::math::fvec3 element, std::size_t i) {
		REQUIRE(dstCopy[i] == element);
	});
	REQUIRE(dstCopy[0].x() == Catch::Approx(1.0f));
	REQUIRE(dstCopy[0].z() == Catch::Approx(-1.0f));
}

TEST_CASE("Test little-endian correctness", "[gltf-tools]") {
	// The test here is merely to verify that the internal deserialization functions correctly treat
	// the input bytes as little-endian, regardless of system endianness.
	// This test is effectively useless on little endian systems, but it should still make sense to keep it.
	std::array<std::byte, 4> integer {{ std::byte(0x0A), std::byte(0x0B), std::byte(0x0C), std::byte(0x0D) }};
	auto deserialized = fastgltf::internal::deserializeComponent<std::uint32_t>(integer.data(), 0);
	REQUIRE(deserialized == 0x0D0C0B0A);
}

TEST_CASE("Test matrix data padding", "[gltf-tools]") {
	// First a case that doesn't require any padding
	std::array<std::uint16_t, 4> unpaddedMat2 {{
	   1, 2,
	   3, 4
	}};
	REQUIRE(fastgltf::getElementByteSize(fastgltf::AccessorType::Mat2, fastgltf::ComponentType::UnsignedShort) == unpaddedMat2.size() * sizeof(std::uint16_t));
	auto umat2 = fastgltf::internal::getAccessorElementAt<fastgltf::math::fmat2x2>(
			fastgltf::ComponentType::UnsignedShort,
			reinterpret_cast<const std::byte*>(unpaddedMat2.data()));
	REQUIRE(umat2[0] == fastgltf::math::fvec2(1, 2));
	REQUIRE(umat2[1] == fastgltf::math::fvec2(3, 4));

	for (std::size_t i = 0; i < fastgltf::getNumComponents(fastgltf::AccessorType::Mat2); ++i) {
		auto val = fastgltf::internal::getAccessorComponentAt<std::uint16_t>(
			fastgltf::ComponentType::UnsignedShort, fastgltf::AccessorType::Mat2, reinterpret_cast<const std::byte*>(unpaddedMat2.data()), i, false);
		REQUIRE(std::uint16_t(i + 1) == val);
	}

	// This will simulate a padded 2x2 matrix with the correct 4-byte padding per column
	std::array<std::uint8_t, 8> paddedMat2 {{
		1, 2, 0, 0,
		3, 4, 0, 0
	}};
	REQUIRE(fastgltf::getElementByteSize(fastgltf::AccessorType::Mat2, fastgltf::ComponentType::UnsignedByte) == paddedMat2.size());
	auto mat2 = fastgltf::internal::getAccessorElementAt<fastgltf::math::fmat2x2>(
			fastgltf::ComponentType::UnsignedByte,
			reinterpret_cast<const std::byte*>(paddedMat2.data()));
	REQUIRE(mat2[0] == fastgltf::math::fvec2(1, 2));
	REQUIRE(mat2[1] == fastgltf::math::fvec2(3, 4));

	for (std::size_t i = 0; i < fastgltf::getNumComponents(fastgltf::AccessorType::Mat2); ++i) {
		auto val = fastgltf::internal::getAccessorComponentAt<std::uint8_t>(
			fastgltf::ComponentType::UnsignedByte, fastgltf::AccessorType::Mat2, reinterpret_cast<const std::byte*>(paddedMat2.data()), i, false);
		REQUIRE(std::uint8_t(i + 1) == val);
	}

	std::array<std::uint8_t, 12> paddedMat3 {{
		1, 2, 3, 0,
		4, 5, 6, 0,
		7, 8, 9, 0
	}};
	REQUIRE(fastgltf::getElementByteSize(fastgltf::AccessorType::Mat3, fastgltf::ComponentType::UnsignedByte) == paddedMat3.size());
	auto mat3 = fastgltf::internal::getAccessorElementAt<fastgltf::math::fmat3x3>(
			fastgltf::ComponentType::UnsignedByte,
			reinterpret_cast<const std::byte*>(paddedMat3.data()));
	REQUIRE(mat3[0] == fastgltf::math::fvec3(1, 2, 3));
	REQUIRE(mat3[1] == fastgltf::math::fvec3(4, 5, 6));
	REQUIRE(mat3[2] == fastgltf::math::fvec3(7, 8, 9));

	for (std::size_t i = 0; i < fastgltf::getNumComponents(fastgltf::AccessorType::Mat3); ++i) {
		auto val = fastgltf::internal::getAccessorComponentAt<std::uint8_t>(
			fastgltf::ComponentType::UnsignedByte, fastgltf::AccessorType::Mat3, reinterpret_cast<const std::byte*>(paddedMat3.data()), i, false);
		REQUIRE(std::uint8_t(i + 1) == val);
	}

	// This now uses 16-bit shorts for the component types.
	std::array<std::uint16_t, 12> padded2BMat3 {{
		1, 2, 3, 0,
		4, 5, 6, 0,
		7, 8, 9, 0
	}};
	REQUIRE(fastgltf::getElementByteSize(fastgltf::AccessorType::Mat3, fastgltf::ComponentType::UnsignedShort) == paddedMat3.size() * sizeof(std::uint16_t));
	auto mat3_2 = fastgltf::internal::getAccessorElementAt<fastgltf::math::fmat3x3>(
			fastgltf::ComponentType::UnsignedShort,
			reinterpret_cast<const std::byte*>(padded2BMat3.data()));
	REQUIRE(mat3_2[0] == fastgltf::math::fvec3(1, 2, 3));
	REQUIRE(mat3_2[1] == fastgltf::math::fvec3(4, 5, 6));
	REQUIRE(mat3_2[2] == fastgltf::math::fvec3(7, 8, 9));

	for (std::size_t i = 0; i < fastgltf::getNumComponents(fastgltf::AccessorType::Mat3); ++i) {
		auto val = fastgltf::internal::getAccessorComponentAt<std::uint16_t>(
			fastgltf::ComponentType::UnsignedShort, fastgltf::AccessorType::Mat3, reinterpret_cast<const std::byte*>(padded2BMat3.data()), i, false);
		REQUIRE(std::uint16_t(i + 1) == val);
	}
}

TEST_CASE("Test matrix transpose", "[gltf-tools]") {
	// First a case that doesn't require any padding
	std::array<float, 4> mat2 {{
		1, 2,
		3, 4
	}};
	REQUIRE(fastgltf::getElementByteSize(fastgltf::AccessorType::Mat2, fastgltf::ComponentType::Float) == mat2.size() * sizeof(float));

	static constexpr std::array<float, 4> transposed {{
		1, 3, 2, 4
	}};
	for (std::size_t i = 0; i < 4; ++i) {
		REQUIRE(float(i + 1) == fastgltf::internal::getAccessorComponentAt<float>(
				fastgltf::ComponentType::Float, fastgltf::AccessorType::Mat2, reinterpret_cast<std::byte*>(mat2.data()), i, false, false));
		REQUIRE(transposed[i] == fastgltf::internal::getAccessorComponentAt<float>(
				fastgltf::ComponentType::Float, fastgltf::AccessorType::Mat2, reinterpret_cast<std::byte*>(mat2.data()), i, false, true));
	}
}

TEST_CASE("Test accessor", "[gltf-tools]") {
	auto lightsLamp = sampleAssets / "Models" / "LightsPunctualLamp" / "glTF";

	fastgltf::GltfFileStream jsonData(lightsLamp / "LightsPunctualLamp.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser(fastgltf::Extensions::KHR_lights_punctual);
	auto asset = parser.loadGltfJson(jsonData, lightsLamp, fastgltf::Options::LoadExternalBuffers,
								 fastgltf::Category::Buffers | fastgltf::Category::BufferViews | fastgltf::Category::Accessors);
	REQUIRE(asset.error() == fastgltf::Error::None);

	REQUIRE(asset->accessors.size() == 15);
	auto& accessors = asset->accessors;

	SECTION("getAccessorElement<std::uint16_t>") {
		auto& firstAccessor = accessors[0];
		REQUIRE(firstAccessor.type == fastgltf::AccessorType::Scalar);
		REQUIRE(firstAccessor.componentType == fastgltf::ComponentType::UnsignedShort);

		REQUIRE(firstAccessor.bufferViewIndex.has_value());
		auto& view = asset->bufferViews[*firstAccessor.bufferViewIndex];

		auto* bufferData = getBufferData(asset->buffers[view.bufferIndex]);
		REQUIRE(bufferData != nullptr);

		auto* checkData = reinterpret_cast<const std::uint16_t*>(bufferData + view.byteOffset
				+ firstAccessor.byteOffset);

		REQUIRE(*checkData == fastgltf::getAccessorElement<std::uint16_t>(asset.get(), firstAccessor, 0));
	}

	{
		auto& secondAccessor = accessors[1];
		REQUIRE(secondAccessor.type == fastgltf::AccessorType::Vec3);
		REQUIRE(secondAccessor.componentType == fastgltf::ComponentType::Float);

		REQUIRE(secondAccessor.bufferViewIndex.has_value());
		auto& view = asset->bufferViews[*secondAccessor.bufferViewIndex];

		auto* bufferData = getBufferData(asset->buffers[view.bufferIndex]);
		REQUIRE(bufferData != nullptr);

		auto* checkData = reinterpret_cast<const fastgltf::math::fvec3*>(bufferData + view.byteOffset
				+ secondAccessor.byteOffset);

		SECTION("getAccessorElement<fastgltf::math::fvec3>") {
			REQUIRE(*checkData == fastgltf::getAccessorElement<fastgltf::math::fvec3>(asset.get(), secondAccessor, 0));
		}

		SECTION("iterateAccessor") {
			auto dstCopy = std::make_unique<fastgltf::math::fvec3[]>(secondAccessor.count);
			std::size_t i = 0;

			fastgltf::iterateAccessor<fastgltf::math::fvec3>(asset.get(), secondAccessor, [&](auto&& v3) {
				dstCopy[i++] = std::forward<fastgltf::math::fvec3>(v3);
			});

			REQUIRE(std::memcmp(dstCopy.get(), checkData, secondAccessor.count * sizeof(fastgltf::math::fvec3)) == 0);
		}

		SECTION("copyFromAccessor") {
			auto dstCopy = std::make_unique<fastgltf::math::fvec3[]>(secondAccessor.count);
			fastgltf::copyFromAccessor<fastgltf::math::fvec3>(asset.get(), secondAccessor, dstCopy.get());
			REQUIRE(std::memcmp(dstCopy.get(), checkData, secondAccessor.count * sizeof(fastgltf::math::fvec3)) == 0);
		}

		SECTION("Iterator test") {
			auto dstCopy = std::make_unique<fastgltf::math::fvec3[]>(secondAccessor.count);
			auto accessor = fastgltf::iterateAccessor<fastgltf::math::fvec3>(asset.get(), secondAccessor);
			for (auto it = accessor.begin(); it != accessor.end(); ++it) {
				dstCopy[std::distance(accessor.begin(), it)] = *it;
			}
			REQUIRE(std::memcmp(dstCopy.get(), checkData, secondAccessor.count * sizeof(fastgltf::math::fvec3)) == 0);
		}

		SECTION("copyComponentsFromAccessor<float>") {
			auto componentCount = fastgltf::getNumComponents(secondAccessor.type);
			auto dstCopy = std::make_unique<float[]>(secondAccessor.count * componentCount);
			fastgltf::copyComponentsFromAccessor<float>(asset.get(), secondAccessor, dstCopy.get());
			fastgltf::iterateAccessorWithIndex<fastgltf::math::fvec3>(asset.get(), secondAccessor, [&](auto&& p1, std::size_t idx) {
				auto p2 = fastgltf::math::fvec3(dstCopy.get()[idx * componentCount + 0],
												dstCopy.get()[idx * componentCount + 1],
												dstCopy.get()[idx * componentCount + 2]);
				REQUIRE(p1 == p2);
			});
		}
	}
}

TEST_CASE("Test sparse accessor", "[gltf-tools]") {
	auto simpleSparseAccessor = sampleAssets / "Models" / "SimpleSparseAccessor" / "glTF";

	fastgltf::GltfFileStream jsonData(simpleSparseAccessor / "SimpleSparseAccessor.gltf");
	REQUIRE(jsonData.isOpen());

	fastgltf::Parser parser;
	auto asset = parser.loadGltfJson(jsonData, simpleSparseAccessor, fastgltf::Options::LoadExternalBuffers,
								 fastgltf::Category::Buffers | fastgltf::Category::BufferViews | fastgltf::Category::Accessors);
	REQUIRE(asset.error() == fastgltf::Error::None);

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

	auto& secondAccessor = asset->accessors[1];
	auto& viewIndices = asset->bufferViews[secondAccessor.sparse->indicesBufferView];
	auto& viewValues = asset->bufferViews[secondAccessor.sparse->valuesBufferView];

	auto& viewData = asset->bufferViews[*secondAccessor.bufferViewIndex];
	auto* bufferData = getBufferData(asset->buffers[viewData.bufferIndex]) + viewData.byteOffset
			+ secondAccessor.byteOffset;
	auto dataStride = viewData.byteStride ? *viewData.byteStride
			: fastgltf::getElementByteSize(secondAccessor.type, secondAccessor.componentType);

	auto* dataIndices = reinterpret_cast<const std::uint16_t*>(getBufferData(asset->buffers[viewIndices.bufferIndex])
			+ viewIndices.byteOffset + secondAccessor.sparse->indicesByteOffset);
	auto* dataValues = reinterpret_cast<const fastgltf::math::fvec3*>(getBufferData(asset->buffers[viewValues.bufferIndex])
			+ viewValues.byteOffset + secondAccessor.sparse->valuesByteOffset);

	auto checkValues = std::make_unique<fastgltf::math::fvec3[]>(secondAccessor.count);

	for (std::size_t i = 0, sparseIndex = 0; i < secondAccessor.count; ++i) {
		if (sparseIndex < secondAccessor.sparse->count && dataIndices[sparseIndex] == i) {
			checkValues[i] = dataValues[sparseIndex];
			++sparseIndex;
		} else {
			checkValues[i] = *reinterpret_cast<const fastgltf::math::fvec3*>(bufferData + dataStride * i);
		}
	}

	SECTION("getAccessorElement") {
		for (std::size_t i = 0; i < secondAccessor.count; ++i) {
			REQUIRE(checkValues[i] == fastgltf::getAccessorElement<fastgltf::math::fvec3>(asset.get(), secondAccessor, i));
		}
	}

	SECTION("iterateAccessor") {
		auto dstCopy = std::make_unique<fastgltf::math::fvec3[]>(secondAccessor.count);
		std::size_t i = 0;

		fastgltf::iterateAccessor<fastgltf::math::fvec3>(asset.get(), secondAccessor, [&](auto&& v3) {
			dstCopy[i++] = std::forward<fastgltf::math::fvec3>(v3);
		});

		REQUIRE(std::memcmp(dstCopy.get(), checkValues.get(), secondAccessor.count * sizeof(fastgltf::math::fvec3)) == 0);
	}

	SECTION("iterateAccessor with idx") {
		auto dstCopy = std::make_unique<fastgltf::math::fvec3[]>(secondAccessor.count);

		fastgltf::iterateAccessorWithIndex<fastgltf::math::fvec3>(asset.get(), secondAccessor, [&](auto&& v3, std::size_t i) {
			dstCopy[i] = std::forward<fastgltf::math::fvec3>(v3);
		});

		REQUIRE(std::memcmp(dstCopy.get(), checkValues.get(), secondAccessor.count * sizeof(fastgltf::math::fvec3)) == 0);
	}

	SECTION("copyFromAccessor") {
		auto dstCopy = std::make_unique<fastgltf::math::fvec3[]>(secondAccessor.count);
		fastgltf::copyFromAccessor<fastgltf::math::fvec3>(asset.get(), secondAccessor, dstCopy.get());
		REQUIRE(std::memcmp(dstCopy.get(), checkValues.get(), secondAccessor.count * sizeof(fastgltf::math::fvec3)) == 0);
	}

	SECTION("Iterator test") {
		auto dstCopy = std::make_unique<fastgltf::math::fvec3[]>(secondAccessor.count);
		auto accessor = fastgltf::iterateAccessor<fastgltf::math::fvec3>(asset.get(), secondAccessor);
		for (auto it = accessor.begin(); it != accessor.end(); ++it) {
			dstCopy[std::distance(accessor.begin(), it)] = *it;
		}
		REQUIRE(std::memcmp(dstCopy.get(), checkValues.get(), secondAccessor.count * sizeof(fastgltf::math::fvec3)) == 0);
	}
}

TEST_CASE("Generate mesh indices", "[gltf-loader]") {
	SECTION("Invalid accessors") {
		// See https://github.com/spnda/fastgltf/issues/160
		// This checks that the generateMeshIndices function guards correctly against invalid
		// accessor indices
		static constexpr std::string_view json = R"({
	"asset": {"version": "2.0"},
	"accessors": [
		{"componentType": 5126, "count": 3, "type": "VEC3", "max": [1,1,0], "min": [0,0,0]}
	],
	"meshes": [
		{"primitives": [{"attributes": {"POSITION": 5}}]}
	]
})";

		auto buf = fastgltf::GltfDataString(json);

		fastgltf::Parser parser;
		auto asset = parser.loadGltf(
			buf, {}, fastgltf::Options::GenerateMeshIndices);

		REQUIRE(asset.error() == fastgltf::Error::InvalidGltf);
	}
}

namespace {
	struct NonTrivialMat2 {
		std::array<float, 4> data { 1.0f, 1.0f, 1.0f, 1.0f };
		constexpr NonTrivialMat2() = default;
		constexpr NonTrivialMat2(float a, float b, float c, float d) : data { a, b, c, d } {}
		constexpr NonTrivialMat2(const NonTrivialMat2& other) : data(other.data) {}
	};
	struct NonTrivialMat3 {
		std::array<float, 9> data { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
		constexpr NonTrivialMat3() = default;
		constexpr NonTrivialMat3(float a, float b, float c, float d, float e, float f, float g, float h, float i)
			: data { a, b, c, d, e, f, g, h, i } {}
		constexpr NonTrivialMat3(const NonTrivialMat3& other) : data(other.data) {}
	};
	static_assert(!std::is_trivially_copyable_v<NonTrivialMat2>);
	static_assert(!std::is_trivially_copyable_v<NonTrivialMat3>);
} // namespace

template <>
struct fastgltf::ElementTraits<NonTrivialMat2> : fastgltf::ElementTraitsBase<NonTrivialMat2, fastgltf::AccessorType::Mat2, float> {};
template <>
struct fastgltf::ElementTraits<NonTrivialMat3> : fastgltf::ElementTraitsBase<NonTrivialMat3, fastgltf::AccessorType::Mat3, float> {};

TEST_CASE("Accessors without bufferView are zero-initialized", "[gltf-loader]") {
	using namespace fastgltf;

	Asset asset;
	asset.accessors.push_back(Accessor {
		.count = 2,
		.type = AccessorType::Mat4,
		.componentType = ComponentType::Float,
	});
	asset.accessors.push_back(Accessor {
		.count = 2,
		.type = AccessorType::Vec4,
		.componentType = ComponentType::Float,
	});
	asset.accessors.push_back(Accessor {
		.count = 2,
		.type = AccessorType::Mat4,
		.componentType = ComponentType::Double,
	});

	// Visits are counted because a reader that yields nothing would otherwise pass every CHECK.
	auto checkAllReaders = [&]<typename T>(const Accessor& acc, const T& expected, const T& sentinel) {
		CHECK(getAccessorElement<T>(asset, acc, acc.count - 1) == expected);

		std::vector<T> copied(acc.count, sentinel);
		copyFromAccessor<T>(asset, acc, copied.data());
		for (const auto& v : copied)
			CHECK(v == expected);

		std::size_t visited = 0;
		iterateAccessor<T>(asset, acc, [&](const T& v) { CHECK(v == expected); ++visited; });
		CHECK(visited == acc.count);

		visited = 0;
		for (const auto& v : iterateAccessor<T>(asset, acc)) {
			CHECK(v == expected);
			++visited;
		}
		CHECK(visited == acc.count);
	};

	SECTION("MAT4 reads as all zeros across all readers") {
		checkAllReaders(asset.accessors[0], math::fmat4x4(0.0f), math::fmat4x4(1.0f));
	}

	SECTION("Quaternion reads as all zeros across all readers") {
		// The default quaternion is the identity, which is what the old zero-initialization produced.
		checkAllReaders(asset.accessors[1], math::fquat(0.0f, 0.0f, 0.0f, 0.0f), math::fquat());
	}

	SECTION("copyFromAccessor zeroes sizeof(ElementType), not source elemSize") {
		// Double MAT4 (128 bytes) read into fmat4x4 (64 bytes): must not overflow dest.
		// Two trailing sentinels hold the full 256 bytes the old code wrote, so an overflow fails
		// these CHECKs instead of corrupting the heap, and is caught without ASan.
		const auto expectedFloat = math::fmat4x4(0.0f);
		const auto sentinelFloat = math::fmat4x4(1.0f);
		std::vector<math::fmat4x4> floatOut(4, sentinelFloat);
		copyFromAccessor<math::fmat4x4>(asset, asset.accessors[2], floatOut.data());
		CHECK(floatOut[0] == expectedFloat);
		CHECK(floatOut[1] == expectedFloat);
		CHECK(floatOut[2] == sentinelFloat);
		CHECK(floatOut[3] == sentinelFloat);

		// Float MAT4 (64 bytes) read into dmat4x4 (128 bytes): must zero full 128 bytes.
		const auto expectedDouble = math::dmat4x4(0.0);
		std::vector<math::dmat4x4> doubleOut(2, math::dmat4x4(1.0));
		copyFromAccessor<math::dmat4x4>(asset, asset.accessors[0], doubleOut.data());
		CHECK(doubleOut[0] == expectedDouble);
		CHECK(doubleOut[1] == expectedDouble);
	}

	SECTION("Non-trivially-copyable MAT2 and MAT3 zero-initialize with matrix padding") {
		// MAT2 and MAT3 are the matrix types whose zero buffer uses column padding.
		STATIC_REQUIRE(internal::zeroElement<NonTrivialMat2>().data == std::array<float, 4> {});
		STATIC_REQUIRE(internal::zeroElement<NonTrivialMat3>().data == std::array<float, 9> {});
	}
}

TEST_CASE("Invalid buffer references yield zero elements", "[gltf-tools]") {
	// validate() is optional, so the accessor helpers must not read out of bounds when an
	// asset references buffer views or buffers that do not exist, or ranges outside the
	// loaded buffer.
	constexpr std::array<float, 2> components {{ 1.5f, 2.5f }};

	auto makeAsset = [&]() {
		fastgltf::static_vector<std::byte> bytes(fastgltf::for_overwrite, sizeof(components));
		std::memcpy(bytes.data(), components.data(), sizeof(components));

		fastgltf::Buffer buffer = {};
		buffer.byteLength = sizeof(components);
		buffer.data = fastgltf::sources::Array { std::move(bytes) };

		fastgltf::BufferView bufferView = {};
		bufferView.bufferIndex = 0;
		bufferView.byteLength = sizeof(components);

		fastgltf::Accessor accessor = {};
		accessor.bufferViewIndex = 0;
		accessor.count = 2;
		accessor.type = fastgltf::AccessorType::Scalar;
		accessor.componentType = fastgltf::ComponentType::Float;

		fastgltf::Asset asset;
		asset.buffers.emplace_back(std::move(buffer));
		asset.bufferViews.emplace_back(std::move(bufferView));
		asset.accessors.emplace_back(std::move(accessor));
		return asset;
	};

	auto sum = [](const fastgltf::Asset& asset) {
		float total = 0;
		for (auto element : fastgltf::iterateAccessor<float>(asset, asset.accessors[0]))
			total += element;
		return total;
	};

	SECTION("Valid asset is unchanged") {
		auto asset = makeAsset();
		REQUIRE(sum(asset) == Catch::Approx(4.0f));
		REQUIRE(fastgltf::getAccessorElement<float>(asset, asset.accessors[0], 1) == Catch::Approx(2.5f));
		REQUIRE(fastgltf::DefaultBufferDataAdapter {}(asset, 0).size() == sizeof(components));
	}

	SECTION("Out-of-range buffer view and buffer indices") {
		auto asset = makeAsset();
		REQUIRE(fastgltf::DefaultBufferDataAdapter {}(asset, 99).empty());

		asset.bufferViews[0].bufferIndex = 99;
		REQUIRE(fastgltf::DefaultBufferDataAdapter {}(asset, 0).empty());
		REQUIRE(sum(asset) == Catch::Approx(0.0f));

		asset = makeAsset();
		asset.accessors[0].bufferViewIndex = 99;
		REQUIRE(sum(asset) == Catch::Approx(0.0f));
		REQUIRE(fastgltf::getAccessorElement<float>(asset, asset.accessors[0], 0) == Catch::Approx(0.0f));
	}

	SECTION("Buffer view range outside the loaded buffer") {
		auto asset = makeAsset();
		asset.bufferViews[0].byteOffset = 1000;
		REQUIRE(fastgltf::DefaultBufferDataAdapter {}(asset, 0).empty());
		REQUIRE(sum(asset) == Catch::Approx(0.0f));

		asset = makeAsset();
		asset.bufferViews[0].byteLength = 1000;
		REQUIRE(fastgltf::DefaultBufferDataAdapter {}(asset, 0).empty());
		REQUIRE(sum(asset) == Catch::Approx(0.0f));
	}

	SECTION("Accessor offset and count outside the buffer view") {
		auto asset = makeAsset();
		asset.accessors[0].byteOffset = 1000;
		REQUIRE(sum(asset) == Catch::Approx(0.0f));
		REQUIRE(fastgltf::getAccessorElement<float>(asset, asset.accessors[0], 0) == Catch::Approx(0.0f));

		asset = makeAsset();
		asset.accessors[0].count = 100;
		// The two valid elements are still read; the rest read as zeros.
		REQUIRE(sum(asset) == Catch::Approx(4.0f));
		REQUIRE(fastgltf::getAccessorElement<float>(asset, asset.accessors[0], 99) == Catch::Approx(0.0f));
	}
}
