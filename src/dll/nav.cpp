// Navigation per world (Documentation/contracts/bot_contracts.md): the world file is read from the
// game's REZ sources, its main BSP becomes a CollisionWorld and the OpenBlood2 graph is built on a
// worker thread; bots pick the result up on the main thread.
#include "dll/nav.h"
#include "dll/kpcbot.h"
#include <map>
#include <mutex>
#include <thread>

namespace
{
std::mutex g_lock;
std::shared_ptr<const KpNav> g_ready;
unsigned g_generation;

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
	if (!nav->graph.build(nav->collision, a, error)) {
		kp_log("nav: %s graph: %s", name.c_str(), error.c_str());
		return nullptr;
	}
	std::map<uint32_t, uint32_t> size;
	for (auto &n : nav->graph.nodes())
		++size[n.component];
	for (auto &[c, n] : size)
		if (n > size[nav->largest])
			nav->largest = c;
	const auto &r = nav->graph.report();
	kp_log("nav: %s from %ls: %zu nodes, %zu edges (walk %llu, drop %llu, jump %llu), %llu components, largest %llu, "
	       "%.2f s",
	       name.c_str(), from.c_str(), nav->graph.nodes().size(), nav->graph.edges().size(), r.walks, r.drops, r.jumps,
	       r.components, r.largest_component, r.seconds);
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
