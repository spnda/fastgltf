/*
 * Copyright (C) 2022 - 2026 Sean Apeler
 * This file is part of fastgltf <https://github.com/spnda/fastgltf>.
 *
 * Permission is hereby granted, free of charge, to any person
 * obtaining a copy of this software and associated documentation
 * files (the "Software"), to deal in the Software without
 * restriction, including without limitation the rights to use,
 * copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following
 * conditions:
 *
 * The above copyright notice and this permission notice shall be
 * included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES
 * OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 * NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
 * HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
 * WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
 * OTHER DEALINGS IN THE SOFTWARE.
 */

#ifndef FASTGLTF_TYPES_HPP
#define FASTGLTF_TYPES_HPP

#if !defined(FASTGLTF_MODULE)
#include <cassert>
#include <span>
#include <string>
#include <vector>
#endif

// Utils header already includes some headers, which we'll try and avoid including twice.
#include <fastgltf/util.hpp>
#include <fastgltf/crc32.hpp>
#include <fastgltf/math.hpp>
#include <fastgltf/uri.hpp>
#include <fastgltf/containers/box.hpp>
#include <fastgltf/containers/optional.hpp>
#include <fastgltf/containers/inplace_vector.hpp>
#include <fastgltf/containers/small_vector.hpp>
#include <fastgltf/containers/static_vector.hpp>

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4514) // unreferenced inline function has been removed
#endif

#define FASTGLTF_QUOTE_Q(x) #x
#define FASTGLTF_QUOTE(x) FASTGLTF_QUOTE_Q(x)

// fastgltf version string. Use FASTGLTF_QUOTE to stringify.
#define FASTGLTF_VERSION 1.0.1

namespace fastgltf {
#if defined(FASTGLTF_USE_64BIT_FLOAT) && FASTGLTF_USE_64BIT_FLOAT
	using num = double;
#else
	using num = float;
#endif

	namespace math {
		FASTGLTF_EXPORT using nvec2 = vec<num, 2>;
		FASTGLTF_EXPORT using nvec3 = vec<num, 3>;
		FASTGLTF_EXPORT using nvec4 = vec<num, 4>;
		FASTGLTF_EXPORT using nquat = quat<num>;
		FASTGLTF_EXPORT using nmat4x4 = mat<num, 4, 4>;
	}

#pragma region Enums
	// clang-format off
	FASTGLTF_EXPORT enum class PrimitiveType : std::uint8_t {
		Points = 0,
		Lines = 1,
		LineLoop = 2,
		LineStrip = 3,
		Triangles = 4,
		TriangleStrip = 5,
		TriangleFan = 6,
	};

	/**
	 * Represents the type of element in the buffer pointed to by the accessor.
	 *
	 * We encode these values with the number of components in their top 8 bits for fast
	 * access & storage. Therefore, use the fastgltf::getNumComponents and fastgltf::getElementByteSize
	 * functions to extract data from this enum.
	 *
	 * 0aaaaabbb, where a is the component num, and b is the type index.
	 */
	FASTGLTF_EXPORT enum class AccessorType : std::uint8_t {
		Invalid = 0,
		Scalar  = ( 1 << 3) | 1,
		Vec2    = ( 2 << 3) | 2,
		Vec3    = ( 3 << 3) | 3,
		Vec4    = ( 4 << 3) | 4,
		Mat2    = ( 4 << 3) | 5,
		Mat3    = ( 9 << 3) | 6,
		Mat4    = (16 << 3) | 7,
	};

	/**
	 * Represents the various types of components an accessor could point at. This describes the
	 * format each component of the structure, which in return is described by fastgltf::AccessorType, is in.
	 *
	 * As the constants used to identify component type in glTF fit within 13-bits, we store them in the lower 13 bits.
	 * The remaining three bits are then used to store the byte width of the type, minus 1, as 8 is not representable
	 * with just three bits.
	 *
	 * To get the byte or bit size of a component, use the fastgltf::getComponentByteSize or fastgltf::getComponentBitSize,
	 * respectively. To get the OpenGL constant for the component type, use fastgltf::getGLComponentType.
	 *
	 * aaabbbbbbbbbbbbb, where a is the byte size, and b the OpenGL type enumeration.
	 */
	FASTGLTF_EXPORT enum class ComponentType : std::uint16_t {
		Invalid         = 0,
		Byte            = (0 << 13) | 5120,
		UnsignedByte    = (0 << 13) | 5121,

		Short           = (1 << 13) | 5122,
		UnsignedShort   = (1 << 13) | 5123,
		/**
		 * Half floats are allowed either when using glTF 2.1 or KHR_accessor_float16.
		 */
		HalfFloat       = (1 << 13) | 5131,

		/**
		 * Signed integers are allowed when using glTF 2.1.
		 */
		Int             = (3 << 13) | 5124,
		UnsignedInt     = (3 << 13) | 5125,
		Float           = (3 << 13) | 5126,

		/**
		 * Signed 64-bit integers are allowed when using glTF 2.1.
		 */
		Int64           = (7 << 13) | 5134,
		/**
		 * Unsigned 64-bit integers are allowed when using glTF 2.1.
		 */
		UnsignedInt64   = (7 << 13) | 5135,
		/**
		 * Doubles are allowed either when using glTF 2.1, KHR_accessor_float64, or with AllowDouble.
		 */
		Double          = (7 << 13) | 5130,
	};

	FASTGLTF_EXPORT enum class Filter : std::uint16_t {
		Nearest = 9728,
		Linear = 9729,
		NearestMipMapNearest = 9984,
		LinearMipMapNearest = 9985,
		NearestMipMapLinear = 9986,
		LinearMipMapLinear = 9987,
	};

	template<>
	struct optional_flag_value<Filter>
		: enum_sentinel_flag_value<Filter, std::numeric_limits<std::underlying_type_t<Filter>>::max()> {};

	static_assert(has_flag_traits<Filter>);

	FASTGLTF_EXPORT enum class Wrap : std::uint16_t {
		ClampToEdge = 33071,
		MirroredRepeat = 33648,
		Repeat = 10497,
	};

	/**
	 * Represents the intended OpenGL GPU buffer type to use with this buffer view.
	 */
	FASTGLTF_EXPORT enum class BufferTarget : std::uint16_t {
		ArrayBuffer = 34962,
		ElementArrayBuffer = 34963,
	};

	template<>
	struct optional_flag_value<BufferTarget>
		: enum_sentinel_flag_value<BufferTarget, std::numeric_limits<std::underlying_type_t<BufferTarget>>::max()> {};

	static_assert(has_flag_traits<BufferTarget>);

	FASTGLTF_EXPORT enum class MimeType : std::uint8_t {
		None = 0,
		JPEG = 1,
		PNG = 2,
		KTX2 = 3,
		DDS = 4,
		GltfBuffer = 5,
		OctetStream = 6,
		WEBP = 7,
		AVIF = 8,
		GltfJson = 9,
		GltfBinary = 10,
	};

	FASTGLTF_EXPORT enum class AnimationInterpolation : std::uint8_t {
		/**
		 * The animated values are linearly interpolated between keyframes. When targeting a
		 * rotation, spherical linear interpolation (slerp) SHOULD be used to interpolate quaternions.
		 */
		Linear = 0,
		/**
		 * The animated values remain constant to the output of the first keyframe, until the next
		 * keyframe.
		 */
		Step = 1,
		/**
		 * The animation’s interpolation is computed using a cubic spline with specified tangents.
		 * The number of output elements MUST equal three times the number of input elements. For
		 * each input element, the output stores three elements, an in-tangent, a spline vertex,
		 * and an out-tangent.
		 */
		CubicSpline = 2,
	};

	FASTGLTF_EXPORT enum class AnimationPath : std::uint8_t {
		/**
		 * The values are the translation along the X, Y, and Z axes.
		 */
		Translation = 1,
		/**
		 * The values are a quaternion in the order x, y, z, w where w is the scalar.
		 */
		Rotation = 2,
		/**
		 * The values are scaling factors along the X, Y, and Z axes.
		 */
		Scale = 3,
		Weights = 4,
	};

	FASTGLTF_EXPORT enum class AlphaMode : std::uint8_t {
		Opaque,
		Mask,
		Blend,
	};

	FASTGLTF_EXPORT enum class MeshoptCompressionMode : std::uint8_t {
		Attributes,
		Triangles,
		Indices,
	};

	FASTGLTF_EXPORT enum class MeshoptCompressionFilter : std::uint8_t {
		None = 0,
		Octahedral,
		Quaternion,
		Exponential,
		Color,
	};

	FASTGLTF_EXPORT enum class LightType : std::uint8_t {
		Directional,
		Spot,
		Point,
	};

	FASTGLTF_EXPORT enum class FASTGLTF_FLAG_ENUM Category : std::uint32_t {
		None                = 0,
		Buffers             = 1 <<  0,
		BufferViews         = 1 <<  1,
		Accessors           = 1 <<  2,
		Images              = 1 <<  3,
		Samplers            = 1 <<  4,
		Textures            = 1 <<  5,
		Animations          = 1 <<  6,
		Cameras             = 1 <<  7,
		Materials           = 1 <<  8,
		Meshes              = 1 <<  9,
		Skins               = 1 << 10,
		Nodes               = 1 << 11,
		Scenes              = 1 << 12,
		Asset               = 1 << 13,
		Shapes		        = 1 << 14,
		PhysicsMaterials	= 1 << 15,
		CollisionFilters	= 1 << 16,
		PhysicsJoints		= 1 << 17,
		Files               = 1 << 18,
		ExternalAssets      = 1 << 19,

		All = ~0u,

		// Includes everything needed for rendering but animations
		OnlyRenderable = All & ~(Animations) & ~(Skins) & ~(Shapes) & ~(PhysicsMaterials) & ~(CollisionFilters) & ~(PhysicsJoints),
		OnlyAnimations = Animations | Accessors | BufferViews | Buffers,
	};

	FASTGLTF_ARITHMETIC_OP_TEMPLATE_MACRO(Category, Category, |)
	FASTGLTF_ARITHMETIC_OP_TEMPLATE_MACRO(Category, Category, &)
	FASTGLTF_ASSIGNMENT_OP_TEMPLATE_MACRO(Category, Category, |)
	FASTGLTF_ASSIGNMENT_OP_TEMPLATE_MACRO(Category, Category, &)
	FASTGLTF_UNARY_OP_TEMPLATE_MACRO(Category, ~)
	// clang-format on

	FASTGLTF_EXPORT enum class CombineMode : std::uint8_t {
		Average,
		Minimum,
		Maximum,
		Multiply,
		Invalid,
	};

	FASTGLTF_EXPORT enum class DriveType : std::uint8_t {
		Linear,
		Angular
	};

	FASTGLTF_EXPORT enum class DriveMode : std::uint8_t {
		Force,
		Acceleration
	};

	FASTGLTF_EXPORT enum class GaussianKernel : std::uint8_t {
		Ellipse,
	};

	FASTGLTF_EXPORT enum class ColorSpace : std::uint8_t {
		srgb_rec709_display,
		lin_rec709_display,
	};

	FASTGLTF_EXPORT enum class Projection : std::uint8_t {
		Perspective,
	};

	FASTGLTF_EXPORT enum class SortingMethod : std::uint8_t {
		CameraDistance,
	};
#pragma endregion

#pragma region ConversionFunctions
	/**
	 * Gets the number of components for each element for the given accessor type. For example, with
	 * a Vec3 accessor type this will return 3, as a Vec3 contains 3 components.
	 */
	FASTGLTF_EXPORT constexpr auto getNumComponents(AccessorType type) noexcept {
		static_assert(std::is_same_v<std::underlying_type_t<AccessorType>, std::uint8_t>);
		return static_cast<std::size_t>(to_underlying(type) >> 3U);
	}

	/**
	 * Returns the number of rows in the given accessor type.
	 */
	FASTGLTF_EXPORT constexpr auto getElementRowCount(AccessorType type) noexcept {
		switch (type) {
			case AccessorType::Mat2:
			case AccessorType::Vec2:
				return static_cast<std::size_t>(2U);
			case AccessorType::Mat3:
			case AccessorType::Vec3:
				return static_cast<std::size_t>(3U);
			case AccessorType::Mat4:
			case AccessorType::Vec4:
				return static_cast<std::size_t>(4U);
			default:
				return static_cast<std::size_t>(1U);
		}
	}

	FASTGLTF_EXPORT constexpr bool isMatrix(AccessorType type) noexcept {
		return type == AccessorType::Mat2 || type == AccessorType::Mat3 || type == AccessorType::Mat4;
	}

	FASTGLTF_EXPORT constexpr auto getComponentByteSize(ComponentType componentType) noexcept {
		static_assert(std::is_same_v<std::underlying_type_t<ComponentType>, std::uint16_t>);
		if (componentType == ComponentType::Invalid)
			return static_cast<std::size_t>(0U);
		return static_cast<std::size_t>(to_underlying(componentType) >> 13U) + 1;
	}

	FASTGLTF_EXPORT constexpr auto getComponentBitSize(ComponentType componentType) noexcept {
		return getComponentByteSize(componentType) * 8U;
	}

	FASTGLTF_EXPORT constexpr auto getElementByteSize(AccessorType type, ComponentType componentType) noexcept {
		const auto componentSize = getComponentByteSize(componentType);
		auto numComponents = getNumComponents(type);
		const auto rowCount = getElementRowCount(type);
		if (isMatrix(type) && (rowCount * componentSize) % 4 != 0) {
			// Matrices need extra padding per-column which affects their size.
			numComponents += rowCount * (4 - (rowCount % 4));
		}
		return numComponents * componentSize;
	}

	/**
	 * Returns the OpenGL component type enumeration for the given component type.
	 * All OpenGL enumerations use GLenum, which is a 32-bit wide integer, which is why
	 * this function returns a std::uint32_t.
	 *
	 * For example, getGLComponentType(ComponentType::Float) will return GL_FLOAT (0x1406).
	 */
	FASTGLTF_EXPORT constexpr auto getGLComponentType(ComponentType type) noexcept {
		static_assert(std::is_same_v<std::underlying_type_t<ComponentType>, std::uint16_t>);
		return static_cast<std::uint32_t>(to_underlying(type) & 0x1FFF); // 2^13 - 1 in hex, to mask the lower 13 bits.
	}

	FASTGLTF_EXPORT constexpr auto isFloatingPoint(ComponentType type) noexcept {
		return
			type == ComponentType::HalfFloat ||
			type == ComponentType::Float ||
			type == ComponentType::Double;
	}

	namespace internal {
		/**
		 * This order matters as we assume that their glTF constant is ascending to index it.
		 */
		inline constexpr std::array components = {
			ComponentType::Byte, // 5120
			ComponentType::UnsignedByte, // 5121
			ComponentType::Short, // 5122
			ComponentType::UnsignedShort, // 5123
			ComponentType::Int, // 5124
			ComponentType::UnsignedInt, // 5125
			ComponentType::Float, // 5126
			ComponentType::Invalid, // 5127
			ComponentType::Invalid, // 5128
			ComponentType::Invalid, // 5129
			ComponentType::Double, // 5130
			ComponentType::HalfFloat, // 5131
			ComponentType::Invalid, // 5132
			ComponentType::Invalid, // 5133
			ComponentType::Int64, // 5134
			ComponentType::UnsignedInt64, // 5135
		};

		[[nodiscard]] constexpr auto getComponentType(const std::underlying_type_t<ComponentType> componentType) noexcept {
			const auto index = static_cast<std::size_t>(componentType - getGLComponentType(ComponentType::Byte));
			if (index >= components.size()) {
				return ComponentType::Invalid;
			}
			return components[index];
		}

		// This order matters as we assume that their glTF constant is ascending to index it.
		inline constexpr std::array accessorTypes = {
			AccessorType::Scalar,
			AccessorType::Vec2,
			AccessorType::Vec3,
			AccessorType::Vec4,
			AccessorType::Mat2,
			AccessorType::Mat3,
			AccessorType::Mat4,
		};

		inline constexpr std::array<std::string_view, 7> accessorTypeNames = {
			"SCALAR",
			"VEC2",
			"VEC3",
			"VEC4",
			"MAT2",
			"MAT3",
			"MAT4"
		};

		[[nodiscard]] constexpr std::string_view getAccessorTypeName(const AccessorType type) noexcept {
			static_assert(std::is_same_v<std::underlying_type_t<AccessorType>, std::uint8_t>);
			if (type == AccessorType::Invalid)
				return "";
			const auto idx = to_underlying(type) & 0x7;
			return accessorTypeNames[idx - 1];
		}

		inline constexpr std::string_view mimeTypeJpeg = "image/jpeg";
		inline constexpr std::string_view mimeTypePng = "image/png";
		inline constexpr std::string_view mimeTypeKtx = "image/ktx2";
		inline constexpr std::string_view mimeTypeDds = "image/vnd-ms.dds";
		inline constexpr std::string_view mimeTypeGltfBuffer = "application/gltf-buffer";
		inline constexpr std::string_view mimeTypeOctetStream = "application/octet-stream";
		inline constexpr std::string_view mimeTypeWebp = "image/webp";
		inline constexpr std::string_view mimeTypeAvif = "image/avif";
		inline constexpr std::string_view mimeTypeGltfJson = "model/gltf+json";
		inline constexpr std::string_view mimeTypeGltfBinary = "model/gltf-binary";

		[[nodiscard]] constexpr std::string_view getMimeTypeString(const MimeType mimeType) noexcept {
			switch (mimeType) {
				case MimeType::JPEG:
					return mimeTypeJpeg;
				case MimeType::PNG:
					return mimeTypePng;
				case MimeType::KTX2:
					return mimeTypeKtx;
				case MimeType::DDS:
					return mimeTypeDds;
				case MimeType::GltfBuffer:
					return mimeTypeGltfBuffer;
				case MimeType::OctetStream:
					return mimeTypeOctetStream;
				case MimeType::WEBP:
					return mimeTypeWebp;
				case MimeType::AVIF:
					return mimeTypeAvif;
				case MimeType::GltfJson:
					return mimeTypeGltfJson;
				case MimeType::GltfBinary:
					return mimeTypeGltfBinary;
				default:
					return "";
			}
		}
		[[nodiscard]] constexpr MimeType getMimeTypeFromString(const std::string_view mime) noexcept {
			switch (crc32c(mime)) {
				case force_consteval<crc32c(mimeTypeJpeg)>: {
					return MimeType::JPEG;
				}
				case force_consteval<crc32c(mimeTypePng)>: {
					return MimeType::PNG;
				}
				case force_consteval<crc32c(mimeTypeKtx)>: {
					return MimeType::KTX2;
				}
				case force_consteval<crc32c(mimeTypeDds)>: {
					return MimeType::DDS;
				}
				case force_consteval<crc32c(mimeTypeGltfBuffer)>: {
					return MimeType::GltfBuffer;
				}
				case force_consteval<crc32c(mimeTypeOctetStream)>: {
					return MimeType::OctetStream;
				}
				case force_consteval<crc32c(mimeTypeWebp)>: {
					return MimeType::WEBP;
				}
				case force_consteval<crc32c(mimeTypeAvif)>: {
					return MimeType::AVIF;
				}
				case force_consteval<crc32c(mimeTypeGltfJson)>: {
					return MimeType::GltfJson;
				}
				case force_consteval<crc32c(mimeTypeGltfBinary)>: {
					return MimeType::GltfBinary;
				}
				default: {
					return MimeType::None;
				}
			}
		}
		[[nodiscard]] constexpr std::string_view getFileExtensionForMime(const MimeType mimeType) noexcept {
			switch (mimeType) {
				case MimeType::JPEG:
					return ".jpeg";
				case MimeType::PNG:
					return ".png";
				case MimeType::KTX2:
					return ".ktx2";
				case MimeType::DDS:
					return ".dds";
				case MimeType::WEBP:
					return ".webp";
				case MimeType::AVIF:
					return ".avif";
				case MimeType::GltfJson:
					return ".gltf";
				case MimeType::GltfBinary:
					return ".glb";
				default:
				case MimeType::None:
				case MimeType::GltfBuffer:
				case MimeType::OctetStream:
					return ".bin";
			}
		}

		inline constexpr std::array<std::string_view, 4> frictionCombineNames {
			"average",
			"minimum",
			"maximum",
			"multiply"
		};

		[[nodiscard]] constexpr std::string_view getFrictionCombineName(const CombineMode frictionCombine) noexcept {
			static_assert(std::is_same_v<std::underlying_type_t<CombineMode>, std::uint8_t>);
			const auto idx = to_underlying(frictionCombine) & 0x3;
			return frictionCombineNames[idx];
		}
	} // namespace internal
#pragma endregion

#pragma region Structs
	/**
	 * Represents the minimum and maximum bounds for glTF accessors in a better interface to avoid
	 * heavy usage of std::variant, which can pollute the user's code needlessly.
	 *
	 * This stores up to @ref internal_array_size in itself to reduce additional heap usage.
	 */
	FASTGLTF_EXPORT class AccessorBoundsArray {
		friend struct optional_flag_value<AccessorBoundsArray>;

	public:
		enum class BoundsType : std::uint8_t {
			int64,
			float64,
		};

	private:
		static constexpr auto max_accessor_components = getNumComponents(AccessorType::Mat4);

		// In the glTF sample assets nearly 99% of accessors use bounds only for scalar or vector types.
		// This way we can skip the extra alloc for nearly every accessor
		static constexpr auto internal_array_size = getNumComponents(AccessorType::Vec4);

		union {
			std::int64_t _ints[internal_array_size];
			double _doubles[internal_array_size];

			std::int64_t* _heap_ints;
			double* _heap_doubles;
		};
		std::uint8_t _size = 0;
		BoundsType _type = BoundsType::int64;

		void clear() noexcept {
			if (_size > internal_array_size) {
				switch (_type) {
					case BoundsType::int64:
						delete[] _heap_ints;
						break;
					case BoundsType::float64:
						delete[] _heap_doubles;
						break;
					default:
						FASTGLTF_UNREACHABLE
				}
			}
			_size = 0;
		}

		void steal(AccessorBoundsArray& other) noexcept {
			// The memcpy call gets sizeof(array) instead of _size * sizeof(element) to allow the
			// compiler to replace the call with fixed size loads & stores
			switch (_type) {
				case BoundsType::int64:
					if (_size > internal_array_size)
						_heap_ints = std::exchange(other._heap_ints, nullptr);
					else
						std::memcpy(_ints, other._ints, sizeof(_ints));
					break;
				case BoundsType::float64:
					if (_size > internal_array_size)
						_heap_doubles = std::exchange(other._heap_doubles, nullptr);
					else
						std::memcpy(_doubles, other._doubles, sizeof(_doubles));
					break;
				default:
					FASTGLTF_UNREACHABLE
			}
		}

	public:
		template <typename T>
		using is_valid_type = is_any_of<T, std::int64_t, double>;
		template <typename T>
		static constexpr auto is_valid_type_v = is_valid_type<T>::value;

		AccessorBoundsArray() noexcept = default; // Empty state for flagged_optional

		explicit AccessorBoundsArray(const std::size_t len, const BoundsType type)
			: _size(static_cast<std::uint8_t>(len)), _type(type) {
			assert(len != 0 && len <= max_accessor_components);

			if (_size > internal_array_size) {
				switch (_type) {
					case BoundsType::int64:
						_heap_ints = new std::int64_t[_size]();
						break;
					case BoundsType::float64:
						_heap_doubles = new double[_size]();
						break;
					default:
						FASTGLTF_UNREACHABLE
				}
			} else {
				switch (_type) {
					case BoundsType::int64:
						for (std::size_t i = 0; i < internal_array_size; ++i)
							_ints[i] = 0;
						break;
					case BoundsType::float64:
						for (std::size_t i = 0; i < internal_array_size; ++i)
							_doubles[i] = 0;
						break;
					default:
						FASTGLTF_UNREACHABLE
				}
			}
		}

		template <typename T>
		requires is_valid_type_v<T>
		static AccessorBoundsArray ForType(const std::size_t len) {
			if constexpr (std::is_same_v<T, std::int64_t>) {
				return AccessorBoundsArray(len, BoundsType::int64);
			} else if constexpr (std::is_same_v<T, double>) {
				return AccessorBoundsArray(len, BoundsType::float64);
			}
			FASTGLTF_UNREACHABLE
		}

		~AccessorBoundsArray() noexcept {
			clear();
		}

		AccessorBoundsArray(const AccessorBoundsArray& other) = delete;
		AccessorBoundsArray(AccessorBoundsArray&& other) noexcept
			: _size(std::exchange(other._size, std::uint8_t{0})), _type(other._type) {
			steal(other);
		}

		AccessorBoundsArray& operator=(const AccessorBoundsArray& other) = delete;
		AccessorBoundsArray& operator=(AccessorBoundsArray&& other) noexcept {
			if (std::addressof(other) != this) {
				clear();

				_size = std::exchange(other._size, std::uint8_t{0});
				_type = other._type;

				steal(other);
			}
			return *this;
		}

		[[nodiscard]] BoundsType type() const noexcept {
			return _type;
		}

		template <typename T>
		requires is_valid_type_v<T>
		[[nodiscard]] bool isType() const noexcept {
			if constexpr (std::is_same_v<T, std::int64_t>) {
				return _type == BoundsType::int64;
			} else if constexpr (std::is_same_v<T, double>) {
				return _type == BoundsType::float64;
			} else {
				FASTGLTF_UNREACHABLE
			}
		}

		[[nodiscard]] std::size_t size() const noexcept {
			return _size;
		}

		template <typename T>
		requires is_valid_type_v<T>
		[[nodiscard]] auto* data() noexcept FASTGLTF_LIFETIMEBOUND {
			assert(isType<T>());
			if constexpr (std::is_same_v<T, std::int64_t>) {
				if (_size > internal_array_size)
					return _heap_ints;
				return _ints;
			} else if constexpr (std::is_same_v<T, double>) {
				if (_size > internal_array_size)
					return _heap_doubles;
				return _doubles;
			} else {
				FASTGLTF_UNREACHABLE
			}
		}

		template <typename T>
		requires is_valid_type_v<T>
		[[nodiscard]] const auto* data() const noexcept FASTGLTF_LIFETIMEBOUND {
			assert(isType<T>());
			if constexpr (std::is_same_v<T, std::int64_t>) {
				if (_size > internal_array_size)
					return _heap_ints;
				return _ints;
			} else if constexpr (std::is_same_v<T, double>) {
				if (_size > internal_array_size)
					return _heap_doubles;
				return _doubles;
			} else {
				FASTGLTF_UNREACHABLE
			}
		}

		template <typename T>
		requires is_valid_type_v<T>
		[[nodiscard]] T get(const std::size_t pos) const {
			assert(pos < size() && isType<T>());
			return data<T>()[pos];
		}

		template <typename T>
		requires is_valid_type_v<T>
		void set(const std::size_t pos, const T value) {
			assert(pos < size() && isType<T>());
			data<T>()[pos] = value;
		}
	};

	template <>
	struct optional_flag_value<AccessorBoundsArray> {
		// An accessor bounds can never have a size of zero, so we use that as our sentinel
		static bool is_empty(const AccessorBoundsArray& array) noexcept {
			return array.size() == 0;
		}
		static void set_empty(AccessorBoundsArray& array) noexcept {
			array.clear();
		}
	};

	FASTGLTF_EXPORT inline constexpr std::size_t dynamic_extent [[deprecated]] = std::dynamic_extent;
	FASTGLTF_EXPORT template <class T, std::size_t E = std::dynamic_extent> using span [[deprecated]] = std::span<T, E>;

	FASTGLTF_EXPORT using CustomBufferId = std::uint64_t;

	/**
	 * Namespace for structs that describe individual sources of data for images and/or buffers.
	 */
	FASTGLTF_EXPORT namespace sources {
		struct BufferView {
			std::size_t bufferViewIndex;
			MimeType mimeType = MimeType::None;
		};

		struct URI {
			std::size_t fileByteOffset;
			box<fastgltf::URI> uri;
			MimeType mimeType = MimeType::None;
		};

		struct Array {
			static_vector<std::byte> bytes;
			MimeType mimeType = MimeType::None;
		};

		/** @note This type is not used by the fastgltf parser and is only used for exporting. Use sources::Array instead when importing intead. */
		struct Vector {
			std::vector<std::byte> bytes;
			MimeType mimeType = MimeType::None;
		};

		struct CustomBuffer {
			CustomBufferId id;
			MimeType mimeType = MimeType::None;
		};

		struct ByteView {
			std::span<const std::byte> bytes;
			MimeType mimeType = MimeType::None;
		};

		struct Fallback {};
	} // namespace sources

	/**
	 * Represents the data source of a buffer or image. These could be a buffer view, a file path
	 * (including offsets), a static_vector (if #Options::LoadExternalBuffers or #Options::LoadGLBBuffers
	 * was specified), or the ID of a custom buffer.
	 *
	 * @note As a user, you should never encounter this variant holding the std::monostate, as that would be an ill-formed glTF,
	 * which fastgltf already checks for while parsing.
	 *
	 * @note For buffers, this variant will never hold a sources::BufferView, as only images are able to reference buffer views as a source.
	 */
	FASTGLTF_EXPORT using DataSource = std::variant<std::monostate, sources::BufferView, sources::URI, sources::Array, sources::Vector, sources::CustomBuffer, sources::ByteView, sources::Fallback>;

	FASTGLTF_EXPORT struct AnimationChannel {
		std::size_t samplerIndex;
		optional<std::size_t> nodeIndex;
		AnimationPath path;
	};

	FASTGLTF_EXPORT struct AnimationSampler {
		std::size_t inputAccessor;
		std::size_t outputAccessor;
		AnimationInterpolation interpolation = AnimationInterpolation::Linear;
	};

	FASTGLTF_EXPORT struct Animation {
		std::vector<AnimationChannel> channels;
		std::vector<AnimationSampler> samplers;

		std::string name;

		/** The glTF 2.1 unique ID of this object; empty when the asset does not declare one. */
		std::string uid {};
	};

	FASTGLTF_EXPORT struct Version {
		// The spec allows all values up to 999999999, and log2(999999999) == 29.897
		std::uint32_t major = 2;
		std::uint32_t minor = 0;

		[[nodiscard]] std::string asString() const {
			return std::to_string(major) + "." + std::to_string(minor);
		}

		// MSVC was being stupid with modules and failed to see std::partial_ordering here idk
		[[nodiscard]] constexpr std::strong_ordering operator<=>(const Version& other) const noexcept {
			if (const auto cmp = major <=> other.major; cmp != 0)
				return cmp;
			return minor <=> other.minor;
		}
		bool operator==(const Version&) const = default;
	};

	FASTGLTF_EXPORT struct AssetInfo {
		std::string copyright;
		std::string generator;
		Version version;
		optional<Version> minVersion;
	};

	FASTGLTF_EXPORT struct Camera {
		struct Orthographic {
			num xmag;
			num ymag;
			num zfar;
			num znear;
		};
		struct Perspective {
			optional<num> aspectRatio;
			num yfov;
			// If omitted, use an infinite projection matrix.
			optional<num> zfar;
			num znear;
		};

		/**
		 * Variant holding either a perspective or a orthographic camera. Use std::holds_alternative
		 * and/or std::get_if to figure out which camera type is being used.
		 */
		std::variant<Perspective, Orthographic> camera;
		std::string name;

		/** The glTF 2.1 unique ID of this object; empty when the asset does not declare one. */
		std::string uid {};
	};

	FASTGLTF_EXPORT struct Skin {
		optional<std::size_t> inverseBindMatrices;
		optional<std::size_t> skeleton;
		std::vector<std::size_t> joints;

		std::string name;

		/** The glTF 2.1 unique ID of this object; empty when the asset does not declare one. */
		std::string uid {};
	};

	FASTGLTF_EXPORT struct Sampler {
		optional<Filter> magFilter;
		optional<Filter> minFilter;
		Wrap wrapS = Wrap::Repeat;
		Wrap wrapT = Wrap::Repeat;

		std::string name;

		/** The glTF 2.1 unique ID of this object; empty when the asset does not declare one. */
		std::string uid {};
	};

	FASTGLTF_EXPORT struct Scene {
		std::vector<std::size_t> nodeIndices;

		std::string name;

		/**
		 * Only ever has a value when EXT_lights_image_based is enabled and used by the asset.
		 * Indexes into Asset::imageBasedLights.
		 */
		optional<std::size_t> imageBasedLightIndex;

		/** The glTF 2.1 unique ID of this object; empty when the asset does not declare one. */
		std::string uid {};
	};

	FASTGLTF_EXPORT struct TRS {
		math::nvec3 translation = math::nvec3(0.f);
		math::nquat rotation = math::nquat(0.f, 0.f, 0.f, 1.f);
		math::nvec3 scale = math::nvec3(1.f);
	};

	FASTGLTF_EXPORT struct Attribute {
		std::string name;
		std::size_t accessorIndex;
	};

	namespace internal {
		template <std::ranges::forward_range R>
		[[nodiscard]] auto findByName(R&& range FASTGLTF_LIFETIMEBOUND, const std::string_view name) noexcept {
			return std::ranges::find(std::forward<R>(range), name, &Attribute::name);
		}
	} // namespace internal

	FASTGLTF_EXPORT struct SphereShape {
		num radius = 0.5;
	};

	FASTGLTF_EXPORT struct BoxShape {
		math::nvec3 size = { 1, 1, 1 };
	};

	FASTGLTF_EXPORT struct CapsuleShape {
		num height = 0.5;

		num radiusBottom = 0.25;

		num radiusTop = 0.25;
	};

	FASTGLTF_EXPORT struct CylinderShape {
		num height = 0.5;

		num radiusBottom = 0.25;

		num radiusTop = 0.25;
	};

	/**
	 * A plane centered at the origin in local space with normal along +Y. sizeX and sizeZ
	 * give a finite extent along the respective axes; zero means infinite. A single-sided
	 * plane collides only from the +Y side.
	 */
	FASTGLTF_EXPORT struct PlaneShape {
		num sizeX = 0;
		num sizeZ = 0;
		bool doubleSided = false;
	};

	FASTGLTF_EXPORT struct Shape {
		std::variant<SphereShape, BoxShape, CapsuleShape, CylinderShape, PlaneShape> data;
		std::string name;
	};

	FASTGLTF_EXPORT struct Motion {
		/**
		 * When true, treat the rigid body as having infinite mass. Its velocity will be constant during simulation
		 */
		bool isKinematic = false;

		/**
		 * The mass of the rigid body. Larger values imply the rigid body is harder to move
		 */
		optional<num> mass;

		/**
		 * Center of mass of the rigid body in node space
		 */
		math::nvec3 centerOfMass = { 0, 0, 0 };

		/**
		 * The principal moments of inertia. Larger values imply the rigid body is harder to rotate
		 */
		optional<math::nvec3> inertialDiagonal;

		/**
		 * The quaternion rotating from inertia major axis space to node space
		 */
		optional<math::nvec4> inertialOrientation;

		/**
		 * Initial linear velocity of the rigid body in node space
		 */
		math::nvec3 linearVelocity = {0, 0, 0};

		/**
		 * Initial angular velocity of the rigid body in node space
		 */
		math::nvec3 angularVelocity = {0, 0, 0};

		/**
		 * A multiplier applied to the acceleration due to gravity
		 */
		num gravityFactor = 1;
	};

	FASTGLTF_EXPORT struct Geometry {
		/**
		 * The index of a top-level `KHR_implicit_shapes.shape`, providing an implicit representation of the geometry
		 */
		optional<std::size_t> shape;

		/**
		 * The index of a glTF `mesh` which provides a mesh representation of the geometry
		 */
		optional<std::size_t> mesh;

		/**
		 * Flag to indicate that the geometry should be a convex hull.
		 */
		bool convexHull;
	};

	FASTGLTF_EXPORT struct PhysicsMaterial {
		num staticFriction = 0.6f;

		num dynamicFriction = 0.6f;

		num restitution = 0.0f;

		CombineMode frictionCombine;

		CombineMode restitutionCombine;
	};

	FASTGLTF_EXPORT struct CollisionFilter {
		/**
		 * An array of arbitrary strings indicating the "system" a node is a member of
		 */
		std::vector<std::string> collisionSystems;

		/**
		 * An array of strings representing the systems which this node can _not_ collide with
		 */
		std::vector<std::string> notCollideWithSystems;

		/**
		 * An array of strings representing the systems which this node can collide with
		 */
		std::vector<std::string> collideWithSystems;
	};

	FASTGLTF_EXPORT struct Collider {
		/**
		 * An object describing the geometrical representation of this collider
		 */
		Geometry geometry;

		/**
		 * Indexes into the top-level `physicsMaterials` and describes how the collider should respond to collisions
		 */
		optional<std::size_t> physicsMaterial;

		/**
		 * Indexes into the top-level `collisionFilters` and describes a filter which determines if this collider should perform collision detection against another collider
		 */
		optional<std::size_t> collisionFilter;
	};

	FASTGLTF_EXPORT struct GeometryTrigger {
		/**
		 * An object describing the geometrical representation of this collider
		 */
		Geometry geometry;

		/**
		 * Indexes into the top-level `collisionFilters` and describes a filter which determines if this collider should perform collision detection against another collider
		 */
		optional<std::size_t> collisionFilter;
	};

	FASTGLTF_EXPORT struct NodeTrigger {

		/**
		 * For compound triggers, the set of descendant glTF nodes with a trigger property that make up this compound trigger
		 */
		std::vector<std::size_t> nodes;
	};

	FASTGLTF_EXPORT using Trigger = std::variant<GeometryTrigger, NodeTrigger>;

	FASTGLTF_EXPORT struct JointLimit {
		/**
		 * The linear axes to constrain (0=X, 1=Y, 2=Z)
		 */
		inplace_vector<uint8_t, 3> linearAxes;

		/**
		 * The angular axes to constrain (0=X, 1=Y, 2=Z)
		 */
		inplace_vector<uint8_t, 3> angularAxes;

		/**
		 * The minimum allowed relative distance/angle
		 */
		optional<num> min;

		/**
		 * The maximum allowed relative distance/angle
		 */
		optional<num> max;

		/**
		 * Optional softness of the limits when beyond the limits
		 */
		optional<num> stiffness;

		/**
		 * Optional spring damping applied when beyond the limits
		 */
		num damping = 0;
	};

	FASTGLTF_EXPORT struct JointDrive {
		/**
		 * Determines if the drive affects is a `linear` or `angular` drive
		 */
		DriveType type;

		/**
		 * Determines if the drive is operating in `force` or `acceleration` mode
		 */
		DriveMode mode;

		/**
		 * The index of the axis which this drive affects
		 */
		uint8_t axis;

		/**
		 * The maximum force that the drive can apply
		 */
		num maxForce;

		/**
		 * The desired relative target between the pivot axes
		 */
		num positionTarget;

		/**
		 * The desired relative velocity of the pivot axes
		 */
		num velocityTarget;

		/**
		 * The drive's stiffness, used to achieve the position target
		 */
		num stiffness = 0;

		/**
		 * The damping factor applied to reach the velocity target
		 */
		num damping = 0;
	};

	FASTGLTF_EXPORT struct PhysicsJoint {
		std::vector<JointLimit> limits;

		/**
		 * Each drive specifies a force to apply along a single axis
		 */
		std::vector<JointDrive> drives;
	};

	FASTGLTF_EXPORT struct Joint {
		std::size_t connectedNode;

		std::size_t joint;

		bool enableCollision = false;
	};

	FASTGLTF_EXPORT struct PhysicsRigidBody {
		optional<Motion> motion;

		optional<Collider> collider;

		optional<Trigger> trigger;

		optional<Joint> joint;
	};

	FASTGLTF_EXPORT struct Node {
		optional<std::size_t> meshIndex;
		optional<std::size_t> skinIndex;
		optional<std::size_t> cameraIndex;

		/**
		 * Only ever non-empty when KHR_lights_punctual is enabled and used by the asset.
		 */
		optional<std::size_t> lightIndex;

		/**
		 * Index into Asset::externalAssets. When set, this node instantiates the referenced
		 * external glTF asset at this point in the scene hierarchy (glTF 2.1).
		 */
		optional<std::size_t> externalAssetIndex;

		std::vector<std::size_t> children;
		std::vector<num> weights;

		/**
		 * Variant holding either the three TRS components; transform, rotation, and scale, or a
		 * transformation matrix, which cannot skew or shear. The latter can be decomposed into
		 * the TRS components by specifying Options::DecomposeNodeMatrices.
		 */
		std::variant<TRS, math::nmat4x4> transform;

		bool visible = true;
		bool selectable = true;
		bool hoverable = true;

		/**
		 * Only ever non-empty when EXT_mesh_gpu_instancing is enabled and used by the asset.
		 */
		std::vector<Attribute> instancingAttributes;

		boxed_optional<PhysicsRigidBody> physicsRigidBody;

		std::string name;

		/** The glTF 2.1 unique ID of this object; empty when the asset does not declare one. */
		std::string uid {};

		[[nodiscard]] auto findInstancingAttribute(const std::string_view attributeName) noexcept FASTGLTF_LIFETIMEBOUND {
			return internal::findByName(instancingAttributes, attributeName);
		}

		[[nodiscard]] auto findInstancingAttribute(const std::string_view attributeName) const noexcept FASTGLTF_LIFETIMEBOUND {
			return internal::findByName(instancingAttributes, attributeName);
		}
	};

	struct DracoCompressedPrimitive {
		std::size_t bufferView;
		std::vector<Attribute> attributes;

		[[nodiscard]] auto findAttribute(const std::string_view name) noexcept FASTGLTF_LIFETIMEBOUND {
			return internal::findByName(attributes, name);
		}

		[[nodiscard]] auto findAttribute(const std::string_view name) const noexcept FASTGLTF_LIFETIMEBOUND {
			return internal::findByName(attributes, name);
		}
	};

	FASTGLTF_EXPORT struct MaterialMapping {
		std::size_t variantIndex;
		std::size_t materialIndex;
	};

	FASTGLTF_EXPORT struct GaussianSplatting {
		GaussianKernel kernel;
		ColorSpace colorSpace;
		Projection projection = Projection::Perspective;
		SortingMethod sortingMethod = SortingMethod::CameraDistance;
	};

	FASTGLTF_EXPORT struct Primitive {
		// Instead of a map, we have a list of attributes here. Each pair contains
		// the name of the attribute and the corresponding accessor index.
		std::vector<Attribute> attributes;
		PrimitiveType type = PrimitiveType::Triangles;

		std::vector<std::vector<Attribute>> targets;

		optional<std::size_t> indicesAccessor;
		optional<std::size_t> materialIndex;

		/**
		 * The mappings data from KHR_material_variants.
		 * If this vector is empty, the normal materialIndex should be used as a fallback.
		 */
		std::vector<MaterialMapping> mappings;

		boxed_optional<DracoCompressedPrimitive> dracoCompression;

		optional<GaussianSplatting> gaussianSplatting;

		[[nodiscard]] auto findAttribute(const std::string_view name) noexcept FASTGLTF_LIFETIMEBOUND {
			return internal::findByName(attributes, name);
		}

		[[nodiscard]] auto findAttribute(const std::string_view name) const noexcept FASTGLTF_LIFETIMEBOUND {
			return internal::findByName(attributes, name);
		}

		[[nodiscard]] auto findTargetAttribute(const std::size_t targetIndex, const std::string_view name) noexcept FASTGLTF_LIFETIMEBOUND {
			return internal::findByName(targets[targetIndex], name);
		}

		[[nodiscard]] auto findTargetAttribute(const std::size_t targetIndex, const std::string_view name) const noexcept FASTGLTF_LIFETIMEBOUND {
			return internal::findByName(targets[targetIndex], name);
		}
	};

	FASTGLTF_EXPORT struct Mesh {
		// Across all glTF sample assets 91% of meshes use a single primitive.
		small_vector<Primitive, 1> primitives;
		std::vector<num> weights;

		std::string name;

		/** The glTF 2.1 unique ID of this object; empty when the asset does not declare one. */
		std::string uid {};
	};

	/**
	 * Texture transform information as per KHR_texture_transform.
	 */
	FASTGLTF_EXPORT struct TextureTransform {
		/**
		 * Rotate the UVs by this many radians counter-clockwise around the origin. This is equivalent to a similar rotation of the image clockwise.
		 */
		num rotation;

		/**
		 * The offset of the UV coordinate origin as a factor of the texture dimensions.
		 */
		math::nvec2 uvOffset = math::nvec2(0);

		/**
		 * The scale factor applied to the components of the UV coordinates.
		 */
		math::nvec2 uvScale = math::nvec2(1);

		/**
		 * Overrides the textureInfo texCoord value if supplied.
		 */
		optional<std::size_t> texCoordIndex;
	};

	FASTGLTF_EXPORT struct TextureInfo {
		std::size_t textureIndex;
		std::size_t texCoordIndex = 0;

		/**
		 * Data from KHR_texture_transform, or empty if the extension wasn't enabled or used.
		 */
		boxed_optional<TextureTransform> transform;
	};

	FASTGLTF_EXPORT struct NormalTextureInfo : TextureInfo {
		num scale = 1.f;
	};

	FASTGLTF_EXPORT struct OcclusionTextureInfo : TextureInfo {
		num strength = 1.f;
	};

	template<>
	struct optional_flag_value<TextureInfo> {
		static constexpr bool is_empty(const TextureInfo& value) noexcept {
			return optional_flag_value<std::size_t>::is_empty(value.textureIndex);
		}
		static void set_empty(TextureInfo& value) noexcept {
			optional_flag_value<std::size_t>::set_empty(value.textureIndex);
			value.transform.reset();
		}
	};
	template <>
	struct optional_flag_value<NormalTextureInfo> : optional_flag_value<TextureInfo> {};
	template <>
	struct optional_flag_value<OcclusionTextureInfo> : optional_flag_value<TextureInfo> {};

	static_assert(has_flag_traits<TextureInfo>);

	namespace internal {
		enum class TextureInfoType {
			Standard,
			NormalTexture,
			OcclusionTexture,
		};
	}

	FASTGLTF_EXPORT struct PBRData {
		/**
		 * The factors for the base color of then material.
		 */
		math::nvec4 baseColorFactor = math::nvec4(1);

		/**
		 * The factor for the metalness of the material.
		 */
		num metallicFactor = 1.0f;

		/**
		 * The factor for the roughness of the material.
		 */
		num roughnessFactor = 1.0f;

		optional<TextureInfo> baseColorTexture;
		optional<TextureInfo> metallicRoughnessTexture;
	};

	FASTGLTF_EXPORT struct MaterialAnisotropy {
		num anisotropyStrength = 0.0f;
		num anisotropyRotation = 0.0f;
		optional<TextureInfo> anisotropyTexture;
	};

	/**
	 * Diffuse transmission information from KHR_materials_diffuse_transmission
	 */
	FASTGLTF_EXPORT struct MaterialDiffuseTransmission {
		num diffuseTransmissionFactor = 0.0f;
		optional<TextureInfo> diffuseTransmissionTexture;
		math::nvec3 diffuseTransmissionColorFactor = math::nvec3(1);
		optional<TextureInfo> diffuseTransmissionColorTexture;
	};

	/**
	 * Specular information from KHR_materials_specular.
	 */
	FASTGLTF_EXPORT struct MaterialSpecular {
		num specularFactor = 1.0f;
		optional<TextureInfo> specularTexture;
		math::nvec3 specularColorFactor = math::nvec3(1);
		optional<TextureInfo> specularColorTexture;
	};

	/**
	 * Iridescence information from KHR_materials_iridescence
	 */
	FASTGLTF_EXPORT struct MaterialIridescence {
		num iridescenceFactor = 0.0f;
		optional<TextureInfo> iridescenceTexture;
		num iridescenceIor = 1.3f;
		num iridescenceThicknessMinimum = 100.0f;
		num iridescenceThicknessMaximum = 400.0f;
		optional<TextureInfo> iridescenceThicknessTexture;
	};

	/**
	 * Volume information from KHR_materials_volume
	 */
	FASTGLTF_EXPORT struct MaterialVolume {
		num thicknessFactor = 0.0f;
		optional<TextureInfo> thicknessTexture;
		num attenuationDistance = std::numeric_limits<num>::infinity();
		math::nvec3 attenuationColor = math::nvec3(1);
	};

	FASTGLTF_EXPORT struct MaterialTransmission {
		num transmissionFactor = 0.0f;
		optional<TextureInfo> transmissionTexture;
	};

	FASTGLTF_EXPORT struct MaterialClearcoat {
		num clearcoatFactor = 0.0f;
		optional<TextureInfo> clearcoatTexture;
		num clearcoatRoughnessFactor = 0.0f;
		optional<TextureInfo> clearcoatRoughnessTexture;
		optional<NormalTextureInfo> clearcoatNormalTexture;
	};

	FASTGLTF_EXPORT struct MaterialSheen {
		math::nvec3 sheenColorFactor = math::nvec3(0);
		optional<TextureInfo> sheenColorTexture;
		num sheenRoughnessFactor = 0.0f;
		optional<TextureInfo> sheenRoughnessTexture;
	};

	/**
	 * Specular/Glossiness information from KHR_materials_pbrSpecularGlossiness.
	 */
	FASTGLTF_EXPORT struct MaterialSpecularGlossiness {
		math::nvec4 diffuseFactor = math::nvec4(1);
		optional<TextureInfo> diffuseTexture;
		math::nvec3 specularFactor = math::nvec3(1);
		num glossinessFactor = 1.0f;
		optional<TextureInfo> specularGlossinessTexture;
	};

	FASTGLTF_EXPORT struct MaterialPackedTextures {
		optional<TextureInfo> occlusionRoughnessMetallicTexture;
		optional<TextureInfo> roughnessMetallicOcclusionTexture;
		optional<TextureInfo> normalTexture;
	};

	FASTGLTF_EXPORT struct MaterialRetroreflection {
		num retroreflectionFactor = 0.0f;
		optional<TextureInfo> retroreflectionTexture;
	};

	FASTGLTF_EXPORT struct Material {
		/**
		 * A set of parameter values that are used to define the metallic-roughness material model
		 * from Physically Based Rendering (PBR) methodology.
		 */
		PBRData pbrData;

		/**
		 * The tangent space normal texture.
		 */
		optional<NormalTextureInfo> normalTexture;
		boxed_optional<OcclusionTextureInfo> occlusionTexture;
		boxed_optional<TextureInfo> emissiveTexture;

		/**
		 * The factors for the emissive color of the material.
		 */
		math::nvec3 emissiveFactor = math::nvec3(0);

		/**
		 * The values used to determine the transparency of the material.
		 */
		AlphaMode alphaMode = AlphaMode::Opaque;

		/**
		 * Determines whether back-face culling should be disabled when using this material.
		 */
		bool doubleSided = false;

		/**
		 * Only true when KHR_materials_unlit is enabled and specified for this material.
		 */
		bool unlit = false;

		/**
		 * The alpha value that determines the upper limit for fragments that
		 * should be discarded for transparency.
		 */
		num alphaCutoff = 0.5f;

		/**
		 * The emissive strength from the KHR_materials_emissive_strength extension. Only set when
		 * the source carried the extension block; absence means the extension wasn't present, not
		 * that the value is 1.0.
		 */
		optional<num> emissiveStrength;

		/**
		 * The index of refraction as specified through KHR_materials_ior. Only set when the source
		 * carried the extension block.
		 */
		optional<num> ior;

		/**
		 * The dispersion factor from KHR_materials_dispersion, specifies as 20/Abbe number (20/V).
		 * Only set when the source carried the extension block.
		 */
		optional<num> dispersion;

		boxed_optional<MaterialAnisotropy> anisotropy;

		boxed_optional<MaterialClearcoat> clearcoat;

		/**
		 * Diffuse transmission information from KHR_materials_diffuse_transmission.
		 */
		boxed_optional<MaterialDiffuseTransmission> diffuseTransmission;

		/**
		 * Iridescence information from KHR_materials_iridescence.
		 */
		boxed_optional<MaterialIridescence> iridescence;

		/**
		 * Retroflection information from KHR_materials_retroreflection.
		 */
		boxed_optional<MaterialRetroreflection> retroreflection;

		boxed_optional<MaterialSheen> sheen;

		/**
		 * Specular information from KHR_materials_specular.
		 */
		boxed_optional<MaterialSpecular> specular;

		/**
		 * Specular/Glossiness information from KHR_materials_pbrSpecularGlossiness.
		 */
		boxed_optional<MaterialSpecularGlossiness> specularGlossiness;

		/**
		 * Specular information from KHR_materials_transmission.
		 */
		boxed_optional<MaterialTransmission> transmission;

		/**
		 * Volume information from KHR_materials_volume
		 */
		boxed_optional<MaterialVolume> volume;

		/**
		 * The index of a packed texture from the MSFT_packing_normalRoughnessMetallic extension,
		 * providing normal, roughness and metallic data.
		 */
		boxed_optional<TextureInfo> packedNormalMetallicRoughnessTexture;

		boxed_optional<MaterialPackedTextures> packedOcclusionRoughnessMetallicTextures;

		std::string name;

		/** The glTF 2.1 unique ID of this object; empty when the asset does not declare one. */
		std::string uid {};
	};

	FASTGLTF_EXPORT struct Texture {
		/**
		 * If no sampler is specified, use a default sampler with repeat wrap and auto filter.
		 */
		optional<std::size_t> samplerIndex;

		/**
		 * The index of the image used by this texture. Either this will have a value,
		 * or one of the following extensions will define a texture index. If no extensions
		 * were enabled while parsing, this will always have a value.
		 */
		optional<std::size_t> imageIndex;

		/**
		 * An optional texture index from the KHR_texture_basisu extension.
		 */
		optional<std::size_t> basisuImageIndex;

		/**
		 * An optional texture index from the MSFT_texture_dds extension.
		 */
		optional<std::size_t> ddsImageIndex;

		/**
		 * An optional texture index from the EXT_texture_webp extension.
		 */
		optional<std::size_t> webpImageIndex;

		/**
		 * An optional texture index from the EXT_texture_avif extension.
		 */
		optional<std::size_t> avifImageIndex;

		std::string name;

		/** The glTF 2.1 unique ID of this object; empty when the asset does not declare one. */
		std::string uid {};
	};

	FASTGLTF_EXPORT struct Image {
		DataSource data;

		std::string name;

		/** The glTF 2.1 unique ID of this object; empty when the asset does not declare one. */
		std::string uid {};
	};

	FASTGLTF_EXPORT struct SparseAccessor {
		std::size_t count;
		std::size_t indicesBufferView;
		std::size_t indicesByteOffset = 0;
		std::size_t valuesBufferView;
		std::size_t valuesByteOffset = 0;
		ComponentType indexComponentType;
	};

	FASTGLTF_EXPORT struct Accessor {
		std::size_t byteOffset = 0;
		std::size_t count;
		bool normalized = false;
		AccessorType type;
		ComponentType componentType;

		optional<AccessorBoundsArray> max;
		optional<AccessorBoundsArray> min;

		// Could have no value for sparse morph targets
		optional<std::size_t> bufferViewIndex;

		boxed_optional<SparseAccessor> sparse;

		std::string name;

		/** The glTF 2.1 unique ID of this object; empty when the asset does not declare one. */
		std::string uid {};

		/**
		 * Helper function that updates the max/min variables dynamically.
		 */
		template <typename T>
		requires AccessorBoundsArray::is_valid_type_v<T>
		void updateBoundsToInclude(T value) {
			if (!max)
				max = AccessorBoundsArray::ForType<T>(1);
			if (!min)
				min = AccessorBoundsArray::ForType<T>(1);

			assert(max->isType<T>() && min->isType<T>());
			assert(max->size() == 1 && min->size() == 1);

			const auto cur_max = max->get<T>(0);
			const auto cur_min = min->get<T>(0);
			if (value > cur_max)
				max->set<T>(0, value);
			if (value < cur_min)
				min->set<T>(0, value);
		}

		/**
		 * Helper function that updates the max/min variables dynamically. Note that the value passed in
		 * needs to be a vector with the same size as max/min
		 */
		template <typename T, std::size_t N>
		requires AccessorBoundsArray::is_valid_type_v<T>
		void updateBoundsToInclude(math::vec<T, N> value) {
			if (!max)
				max = AccessorBoundsArray::ForType<T>(value.size());
			if (!min)
				min = AccessorBoundsArray::ForType<T>(value.size());

			assert(max->isType<T>() && min->isType<T>());
			assert(max->size() == value.size() && min->size() == value.size());

			for (std::size_t i = 0; i < value.size(); ++i) {
				const auto cur_max = max->get<T>(i);
				const auto cur_min = min->get<T>(i);
				if (value[i] > cur_max)
					max->set<T>(i, value[i]);
				if (value[i] < cur_min)
					min->set<T>(i, value[i]);
			}
		}
	};

	FASTGLTF_EXPORT struct CompressedBufferView {
		std::size_t bufferIndex;
		std::size_t byteOffset;
		std::size_t byteLength;
		std::size_t count;
		MeshoptCompressionMode mode;
		MeshoptCompressionFilter filter;

		std::size_t byteStride;
	};

	FASTGLTF_EXPORT struct BufferView {
		std::size_t bufferIndex;
		std::size_t byteOffset = 0;
		std::size_t byteLength;

		optional<std::size_t> byteStride;
		optional<BufferTarget> target;

		/**
		 * Data from EXT_meshopt_compression or KHR_meshopt_compression, or empty if the extension was not enabled or used.
		 */
		boxed_optional<CompressedBufferView> meshoptCompression;

		std::string name;

		/** The glTF 2.1 unique ID of this object; empty when the asset does not declare one. */
		std::string uid {};
	};

	FASTGLTF_EXPORT struct Buffer {
		std::size_t byteLength;

		DataSource data;

		std::string name;

		/** The glTF 2.1 unique ID of this object; empty when the asset does not declare one. */
		std::string uid {};
	};

	/**
	 * An entry of the top-level "files" array introduced with glTF 2.1, which unifies how
	 * external, embedded, and packaged resources of any type are referenced.
	 */
	FASTGLTF_EXPORT struct File {
		DataSource data;

		/**
		 * The MIME type declared in the asset, stored verbatim. Unlike buffers and images this
		 * is required, and may be any MIME type, which is why this is not a MimeType enum value.
		 * The data source's mimeType is additionally set when the string is a known MimeType.
		 */
		std::string mimeType;

		std::string name;

		/** The glTF 2.1 unique ID of this object; empty when the asset does not declare one. */
		std::string uid {};
	};

	/**
	 * An entry of the top-level "externalAssets" array introduced with glTF 2.1. References a
	 * glTF asset through the Asset::files array, which nodes can instantiate through
	 * Node::externalAssetIndex. fastgltf does not load or parse the referenced asset itself,
	 * and does not detect cross-file reference cycles; both are the application's responsibility.
	 */
	FASTGLTF_EXPORT struct ExternalAsset {
		/**
		 * Index into Asset::files, pointing at the referenced glTF file.
		 */
		std::size_t fileIndex;

		std::string name;

		/** The glTF 2.1 unique ID of this object; empty when the asset does not declare one. */
		std::string uid {};
	};

	FASTGLTF_EXPORT struct Light {
		LightType type;
		/** RGB light color in linear space. */
		math::nvec3 color;

		/** Point and spot lights use candela (lm/sr) while directional use lux (lm/m^2) */
		num intensity;
		/** Range for point and spot lights. If not present, range is infinite. */
		optional<num> range;

		/** The inner and outer cone angles only apply to spot lights */
		optional<num> innerConeAngle;
		optional<num> outerConeAngle;

		std::string name;
	};

	/**
	 * A single EXT_lights_image_based light: an HDR cubemap prefiltered into specular mips with
	 * an SH9 irradiance approximation. Specular images are stored mip-major with 6 image indices
	 * per mip (face order +X, -X, +Y, -Y, +Z, -Z).
	 */
	FASTGLTF_EXPORT struct ImageBasedLight {
		num intensity = 1;
		/** Rotation applied to the cubemap (XYZW quaternion). */
		math::nquat rotation = math::nquat(0, 0, 0, 1);
		/** Pixel dimension of the highest-resolution specular mip. */
		std::uint32_t specularImageSize = 0;
		/** One entry per mip, each is 6 image indices (+X, -X, +Y, -Y, +Z, -Z). */
		std::vector<std::array<std::size_t, 6>> specularImages;
		/** 9 SH coefficients (L00, L1-1, L10, L11, L2-2, L2-1, L20, L21, L22). */
		std::array<math::nvec3, 9> irradianceCoefficients;

		std::string name;
	};

	FASTGLTF_EXPORT class Parser;

	FASTGLTF_EXPORT class Asset {
		friend class Parser;

	public:
		AssetInfo assetInfo;
		std::vector<std::string> extensionsUsed;
		std::vector<std::string> extensionsRequired;

		optional<std::size_t> defaultScene;
		std::vector<Accessor> accessors;
		std::vector<Animation> animations;
		std::vector<Buffer> buffers;
		std::vector<BufferView> bufferViews;
		std::vector<CollisionFilter> collisionFilters;
		std::vector<Camera> cameras;
		std::vector<ExternalAsset> externalAssets;
		std::vector<File> files;
		std::vector<Image> images;
		std::vector<Light> lights;
		std::vector<Material> materials;
		std::vector<Mesh> meshes;
		std::vector<Node> nodes;
		std::vector<PhysicsMaterial> physicsMaterials;
		std::vector<PhysicsJoint> physicsJoints;
		std::vector<Sampler> samplers;
		std::vector<Scene> scenes;
		std::vector<ImageBasedLight> imageBasedLights;
		std::vector<Shape> shapes;
		std::vector<Skin> skins;
		std::vector<Texture> textures;

		std::vector<std::string> materialVariants;

		// Keeps tracked of categories that were actually parsed.
		Category availableCategories = Category::None;

		explicit Asset() = default;
		explicit Asset(const Asset& other) = delete;
		Asset(Asset&& other) noexcept = default;

		Asset& operator=(const Asset& other) = delete;
		Asset& operator=(Asset&& other) noexcept = default;
	};
#pragma endregion
} // namespace fastgltf

#ifdef _MSC_VER
#pragma warning(pop)
#endif

#endif
