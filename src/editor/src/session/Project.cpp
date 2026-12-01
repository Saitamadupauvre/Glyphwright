#include "gw/editor/session/Project.hpp"
#include <fstream>
#include <sstream>
#include <system_error>
#include "gw/Hierarchy.hpp"
#include "gw/Collider2D.hpp"
#include "gw/Sprite.hpp"
#include "gw/Transform.hpp"
#include "gw/Velocity.hpp"
#include "gw/editor/cli/project_locator.hpp"
#include "gw/scene/JsonValue.hpp"
#include "gw/scene/SceneJson.hpp"

namespace gw::editor::session {

namespace fs = std::filesystem;

namespace {

bool read_file(const fs::path& path, std::string& out) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    std::stringstream buffer;
    buffer << file.rdbuf();
    out = buffer.str();
    return true;
}

ProjectLoadResult fail(std::string message) {
    ProjectLoadResult result;
    result.error = std::move(message);
    return result;
}

} // namespace

fs::path default_game_module_path(const fs::path& root) {
#if defined(_WIN32)
    constexpr const char* extension = ".dll";
#elif defined(__APPLE__)
    constexpr const char* extension = ".dylib";
#else
    constexpr const char* extension = ".so";
#endif
    return root / "build" / "bin" / (std::string("game_logic") + extension);
}

ProjectLoadResult load_project(const fs::path& start) {
    std::optional<fs::path> root = cli::find_project_root(start);
    if (!root) {
        return fail("no " + std::string(cli::kProjectManifestName) + " found in '" + start.string() +
                    "' or any parent directory");
    }

    const fs::path manifestPath = *root / cli::kProjectManifestName;
    std::string text;
    if (!read_file(manifestPath, text)) return fail("cannot read '" + manifestPath.string() + "'");

    detail::JsonValue document;
    if (!detail::parseJson(text, document)) return fail("'" + manifestPath.string() + "' is not valid JSON");
    const detail::JsonObject* object = detail::asObject(document);
    if (object == nullptr) return fail("'" + manifestPath.string() + "' must contain a JSON object");

    Project project;
    project.root = *root;
    project.name = root->filename().string();
    if (const detail::JsonValue* name = detail::findMember(*object, "name")) {
        if (const std::string* value = detail::asString(*name)) project.name = *value;
    }

    const detail::JsonValue* scene = detail::findMember(*object, "defaultScene");
    const std::string* sceneName = scene ? detail::asString(*scene) : nullptr;
    if (sceneName == nullptr || sceneName->empty()) {
        return fail("'" + manifestPath.string() + "' is missing a \"defaultScene\" string");
    }
    project.scenePath = *root / *sceneName;

    project.gameModulePath = default_game_module_path(*root);
    if (const detail::JsonValue* module = detail::findMember(*object, "gameModule")) {
        if (const std::string* value = detail::asString(*module)) project.gameModulePath = *root / *value;
    }

    ProjectLoadResult result;
    result.ok = true;
    result.project = std::move(project);
    return result;
}

const std::vector<SceneComponentBinding>& engine_scene_bindings() {
    static const std::vector<SceneComponentBinding> bindings = {
        {std::type_index(typeid(Transform)), "gw::Transform"},
        {std::type_index(typeid(Hierarchy)), "gw::Hierarchy"},
        {std::type_index(typeid(Sprite)), "gw::Sprite"},
        {std::type_index(typeid(Velocity)), "gw::Velocity"},
        {std::type_index(typeid(Collider2D)), "gw::Collider2D"},
    };
    return bindings;
}

const std::vector<ComponentType>& engine_component_types() {
    static const std::vector<ComponentType> types = {
        make_component_type<Transform>("gw::Transform"),
        make_component_type<Hierarchy>("gw::Hierarchy"),
        make_component_type<Sprite>("gw::Sprite"),
        make_component_type<Velocity>("gw::Velocity"),
        make_component_type<Collider2D>("gw::Collider2D"),
    };
    return types;
}

std::string save_scene(const World& world, const ReflectionRegistry& registry, const fs::path& scenePath) {
    const std::string text = serialize_scene_json(world, registry, engine_scene_bindings());
    fs::path temporary = scenePath;
    temporary += ".tmp";

    std::error_code ec;
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        file << text;
        file.close();
        if (!file) {
            fs::remove(temporary, ec);
            return "cannot write scene '" + scenePath.string() + "'";
        }
    }

    fs::rename(temporary, scenePath, ec);
    if (ec) {
        const std::string reason = ec.message();
        fs::remove(temporary, ec);
        return "cannot save scene '" + scenePath.string() + "': " + reason;
    }
    return {};
}

SceneLoadResult load_scene(World& world, const ReflectionRegistry& registry, const Project& project) {
    world.clear();

    SceneLoadResult result;
    std::string text;
    if (!read_file(project.scenePath, text)) {
        result.error = "cannot read scene '" + project.scenePath.string() + "'";
        return result;
    }

    SceneDeserializeResult parsed = deserialize_scene_json(world, registry, engine_scene_bindings(), text);
    if (!parsed.ok) {
        world.clear();
        result.error = "scene '" + project.scenePath.string() + "' is invalid:";
        for (const std::string& error : parsed.errors) result.error += "\n  " + error;
        return result;
    }

    result.ok = true;
    return result;
}

} // namespace gw::editor::session
