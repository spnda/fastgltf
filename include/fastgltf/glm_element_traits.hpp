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

#ifndef FASTGLTF_GLM_TRAITS_HPP
#define FASTGLTF_GLM_TRAITS_HPP

#include <fastgltf/tools.hpp>

// If we find glm in the default include path, we'll also include it ourselfs.
// However, it is generally expected that the user will include glm before including this header.
#if __has_include(<glm/glm.hpp>)
#include <glm/glm.hpp>
#endif

namespace fastgltf {

template <glm::length_t N, typename T, glm::qualifier Q>
requires isComponentType<T> && (2 <= N) && (N <= 4)
struct ElementTraits<glm::vec<N, T, Q>> : ElementTraitsBase<
	glm::vec<N, T, Q>, N == 2 ? AccessorType::Vec2 : (N == 3) ? AccessorType::Vec3 : AccessorType::Vec4, T> {};

template <glm::length_t N, typename T, glm::qualifier Q>
requires isComponentType<T> && (2 <= N) && (N <= 4)
struct ElementTraits<glm::mat<N, N, T, Q>> : ElementTraitsBase<
	glm::mat<N, N, T, Q>, N == 2 ? AccessorType::Mat2 : (N == 3) ? AccessorType::Mat3 : AccessorType::Mat4, T> {};

} // namespace fastgltf

#endif
