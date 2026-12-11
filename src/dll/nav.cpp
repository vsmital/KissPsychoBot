// Navigation per world (Documentation/contracts/bot_contracts.md): the world file is read from the
// game's REZ sources, its main BSP becomes a CollisionWorld and the OpenBlood2 graph is built on a
// worker thread; bots pick the result up on the main thread.
#include "dll/nav.h"
#include "dll/kpcbot.h"
#include <fstream>
#include <map>
#include <mutex>
#include <thread>

namespace
{
std::mutex g_lock;
std::shared_ptr<const KpNav> g_ready;
unsigned g_generation;

// Cache file for a graph key: %LOCALAPPDATA%\kpcbot\nav\<key>.nav (the key covers every input).
std::wstring cache_path(const OpenBlood2::Sha256Digest &key)
{
	wchar_t dir[MAX_PATH];
	if (!GetEnvironmentVariableW(L"LOCALAPPDATA", dir, MAX_PATH))
		return {};
	std::wstring path = std::wstring(dir) + L"\\kpcbot";
	CreateDirectoryW(path.c_str(), nullptr);
	path += L"\\nav";
	CreateDirectoryW(path.c_str(), nullptr);
	auto text = OpenBlood2::digest_text(key);
	return path + L"\\" + std::wstring(text.begin(), text.end()) + L".nav";
}

std::shared_ptr<KpNav> build(const std::string &name)
{
	auto nav = std::make_shared<KpNav>();
	nav->world = name;
	wchar_t exe[MAX_PATH];
	GetModuleFileNameW(nullptr, exe, MAX_PATH);
	std::wstring dir = exe;
	dir.resize(dir.find_last_of(L"\\/"));
	std::vector<uint8_t> bytes;
	std::wstring from;
	std::string error;
	if (!kpc::rez_read(kpc::rez_sources(GetCommandLineW(), dir), name + ".dat", bytes, &from)) {
		kp_log("nav: %s.dat not found in the game's resources", name.c_str());
		return nullptr;
	}
	if (!kpc::read_world(bytes, nav->data, error)) {
		kp_log("nav: %s: %s", name.c_str(), error.c_str());
		return nullptr;
	}
	auto model = nav->data.main.model;
	// A surface blocks a default mover only when its clip mask shares bits 0-1 (world.md).
	for (size_t i = 0; i < model.surfaces.size(); ++i)
		if (!(nav->data.main.clip[i] & 3))
			model.surfaces[i].flags &= ~1u;
	if (!nav->collision.build(model, error)) {
		kp_log("nav: %s collision: %s", name.c_str(), error.c_str());
		return nullptr;
	}
	auto &a = nav->agent;
	a.half = {kBodyHalfX + .5f, kBodyHalfY + .5f, kBodyHalfX + .5f};
	a.step = kStepHeight;
	a.gravity = kGravity;
	a.jump_speed = kJumpSpeed;
	a.run = kRunSpeed;
	a.jump = kJumpSpeed * kJumpSpeed / (2 * kGravity);
	ULONGLONG start = GetTickCount64();
	auto key = OpenBlood2::navigation_key(nav->collision, a).finish();
	auto path = cache_path(key);
	bool cached = false;
	if (!path.empty()) {
		std::ifstream in(path, std::ios::binary);
		std::vector<uint8_t> image((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
		if (!image.empty()) {
			cached = nav->graph.deserialize(image, key, nav->collision.revision(), error);
			if (!cached)
				kp_log("nav: %s cache refused: %s", name.c_str(), error.c_str());
		}
	}
	if (!cached) {
		if (!nav->graph.build(nav->collision, a, error)) {
			kp_log("nav: %s graph: %s", name.c_str(), error.c_str());
			return nullptr;
		}
		if (!path.empty()) {
			auto image = nav->graph.serialize(key);
			std::wstring tmp = path + L".tmp";
			{
				std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
				out.write(reinterpret_cast<const char *>(image.data()), static_cast<std::streamsize>(image.size()));
			}
			if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
				DeleteFileW(tmp.c_str());
		}
	}
	// Solid models: radius about 28 units at scale 1 (unmapped model dimensions; bot_contracts.md).
	std::vector<uint32_t> solid_nodes;
	nav->item_blocked.assign(nav->data.objects.size(), false);
	size_t models = 0;
	for (auto &o : nav->data.objects) {
		if (!o.solid || !o.has_pos)
			continue;
		++models;
		float r = 28 * o.scale + kBodyHalfX;
		const auto &nodes = nav->graph.nodes();
		for (uint32_t n = 0; n < nodes.size(); ++n) {
			auto p = nodes[n].position;
			if ((p.x - o.pos.x) * (p.x - o.pos.x) + (p.z - o.pos.z) * (p.z - o.pos.z) < r * r &&
			    fabs(p.y - o.pos.y) < kBodyHalfY + 48 * o.scale)
				solid_nodes.push_back(n);
		}
		for (size_t i = 0; i < nav->data.objects.size(); ++i) {
			auto q = nav->data.objects[i].pos;
			if (nav->data.objects[i].has_pos &&
			    (q.x - o.pos.x) * (q.x - o.pos.x) + (q.z - o.pos.z) * (q.z - o.pos.z) < r * r &&
			    fabs(q.y - o.pos.y) < 120 * o.scale)
				nav->item_blocked[i] = true;
		}
	}
	if (!solid_nodes.empty()) {
		std::unordered_set<uint32_t> blocked(solid_nodes.begin(), solid_nodes.end());
		const auto &nodes = nav->graph.nodes();
		const auto &edges = nav->graph.edges();
		for (auto &n : nodes)
			for (uint32_t e = n.first; e < n.first + n.count; ++e)
				if (blocked.count(edges[e].to))
					nav->solid_edges.insert(e);
	}
	kp_log("nav: %zu solid models block %zu nodes, %zu links", models, solid_nodes.size(), nav->solid_edges.size());
	std::map<uint32_t, uint32_t> size;
	for (auto &n : nav->graph.nodes())
		++size[n.component];
	for (auto &[c, n] : size)
		if (n > size[nav->largest])
			nav->largest = c;
	const auto &r = nav->graph.report();
	kp_log("nav: %s from %ls%s: %zu nodes, %zu edges (walk %llu, drop %llu, jump %llu), %llu components, largest %llu, "
	       "%.2f s (build %.2f s)",
	       name.c_str(), from.c_str(), cached ? " (cached graph)" : "", nav->graph.nodes().size(), nav->graph.edges().size(), r.walks, r.drops, r.jumps,
	       r.components, r.largest_component, (GetTickCount64() - start) / 1000.0, r.seconds);
	return nav;
}
} // namespace

void kp_nav_world_loaded(const char *name)
{
	unsigned generation;
	{
		std::lock_guard<std::mutex> lock(g_lock);
		g_ready.reset();
		generation = ++g_generation;
	}
	std::thread([name = std::string(name), generation] {
		auto nav = build(name);
		std::lock_guard<std::mutex> lock(g_lock);
		if (generation == g_generation)
			g_ready = nav;
	}).detach();
}

std::shared_ptr<const KpNav> kp_nav()
{
	std::lock_guard<std::mutex> lock(g_lock);
	return g_ready;
}
