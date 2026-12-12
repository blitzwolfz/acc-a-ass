#pragma once

#include "Game/Types.hpp"

namespace Math {

	inline constexpr float Pi = 3.14159265358979f;
	inline constexpr float DegToRad = Pi / 180.0f;
	inline constexpr float RadToDeg = 180.0f / Pi;

	struct Vec3 {
		float x = 0.0f;
		float y = 0.0f;
		float z = 0.0f;

		Vec3() = default;
		constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
		Vec3(const NativeVector3& v) : x(v.x), y(v.y), z(v.z) {}

		Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
		Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
		Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }

		float Dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
		float Length() const { return std::sqrt(Dot(*this)); }
		Vec3 Normalized() const
		{
			const float length = Length();
			return length > 1e-5f ? *this * (1.0f / length) : Vec3{};
		}
	};

	// RAGE rotation: degrees, x = pitch, z = heading. Heading 0 faces +Y, positive turns left.
	inline Vec3 RotationToDirection(const Vec3& rotation)
	{
		const float pitch = rotation.x * DegToRad;
		const float heading = rotation.z * DegToRad;
		const float flat = std::abs(std::cos(pitch));
		return {-std::sin(heading) * flat, std::cos(heading) * flat, std::sin(pitch)};
	}

	inline float DirectionToHeading(const Vec3& direction)
	{
		return std::atan2(-direction.x, direction.y) * RadToDeg;
	}

	inline float DirectionToPitch(const Vec3& direction)
	{
		return std::atan2(direction.z, std::sqrt(direction.x * direction.x + direction.y * direction.y)) * RadToDeg;
	}

	inline float WrapDegrees(float degrees)
	{
		degrees = std::fmod(degrees + 180.0f, 360.0f);
		if (degrees < 0.0f)
			degrees += 360.0f;
		return degrees - 180.0f;
	}

	inline float AngleBetween(const Vec3& a, const Vec3& b)
	{
		return std::acos(std::clamp(a.Dot(b), -1.0f, 1.0f)) * RadToDeg;
	}

	inline float SmoothFactor(float speed, float dt)
	{
		return 1.0f - std::exp(-speed * dt);
	}

}
