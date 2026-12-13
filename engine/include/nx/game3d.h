#pragma once
#include <array>
#include <memory>
#include <string>
#include <vector>

#include "nx/ecs.h"
#include "nx/image.h"
#include "nx/math.h"

namespace nx {

struct Mesh {
    std::vector<Vec3> pos, normal;
    std::vector<Vec2> uv;
    std::vector<std::array<std::uint32_t, 3>> tris;
    static std::shared_ptr<Mesh> cube(float size = 1);
    static std::shared_ptr<Mesh> plane(float size = 1, int tiles = 1);
    static std::shared_ptr<Mesh> sphere(float radius = 0.5f, int rings = 12, int segments = 20);
    /// Wavefront OBJ: v / vt / vn / f (многоугольники режутся на треугольники). Отрицательные индексы поддерживаются.
    static std::shared_ptr<Mesh> parseObj(const std::string& text, std::string* err = nullptr);
    static std::shared_ptr<Mesh> loadObj(const std::string& path, std::string* err = nullptr);
};

struct Transform3D {
    Vec3 pos, rotation, scale{1, 1, 1};   ///< rotation — углы Эйлера (радианы), порядок Y·X·Z
    Mat4 matrix() const { return Mat4::translate(pos) * Mat4::rotationY(rotation.y) * Mat4::rotationX(rotation.x) * Mat4::rotationZ(rotation.z) * Mat4::scale(scale); }
};

struct MeshRenderer {
    std::shared_ptr<Mesh> mesh;
    Color color{200, 200, 200, 255};
    std::shared_ptr<Image> texture;       ///< необязательная; умножается на color
    bool visible = true;
};

struct Body3D { Vec3 vel; float gravityScale = 1; bool kinematic = false; bool onGround = false; };
struct Box3D { Vec3 half{0.5f, 0.5f, 0.5f}; Vec3 offset; bool trigger = false; };
struct Contact3D { Entity a, b; bool trigger; };

struct PhysicsWorld3D {
    Vec3 gravity{0, -9.8f, 0};            ///< y вверх
    std::vector<Contact3D> contacts;
    void step(Registry& r, float dt);
};

struct Camera3D {
    Vec3 pos{0, 2, 6}, target{0, 0, 0}, up{0, 1, 0};
    float fovY = radians(60), zNear = 0.1f, zFar = 200;
    Color clear{25, 28, 40, 255};
    Vec3 lightDir{-0.4f, -1.f, -0.3f};     ///< направление света (куда светит)
    float ambient = 0.25f;
};

/// Программная растеризация: z-буфер, отсечение по ближней плоскости, отбрасывание задних граней, свет по Ламберту,
/// перспективно-корректные текстуры. Это CPU-рендер — для небольших сцен, не замена видеокарте.
void renderScene3D(Registry& r, Image& frame, const Camera3D& cam);

/// Луч против AABB-коллайдеров сцены. Возвращает ближайшую сущность или kNullEntity; в *dist — расстояние.
Entity raycast3D(Registry& r, Vec3 origin, Vec3 dir, float maxDist, float* dist = nullptr);

}  // namespace nx
