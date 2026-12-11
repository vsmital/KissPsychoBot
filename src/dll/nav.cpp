// Navigation per world (Documentation/contracts/bot_contracts.md): the world file is read from the
// game's REZ sources, its main BSP becomes a CollisionWorld and the OpenBlood2 graph is built on a
// worker thread; bots pick the result up on the main thread.
#include "dll/nav.h"
#include "dll/kpcbot.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <tuple>
#include <map>
#include <set>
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

// Grapple links (items.md, Grapple): the client pulls the player in a straight line toward the point and
// stops 75 units short (or 100 when blocked), gravity off; released, the player drops. A link joins a node
// whose eye sees the point within 4096 units to the node under the release spot, only between different
// components and only for drops without fall damage (510 below the take-off; 450 kept).
void add_grapples(KpNav &nav)
{
	using OpenBlood2::CollisionHit;
	using OpenBlood2::CollisionQuery;
	const DVector body = {kBodyHalfX, kBodyHalfY, kBodyHalfX}, ray = {1, 1, 1};
	auto hits = [&](DVector a, DVector b, DVector half, CollisionHit &hit) {
		return nav.collision.sweep(a, b, half, hit, 0.01, OpenBlood2::StartOverlap::Leave) == CollisionQuery::Hit;
	};
	struct Candidate {
		uint32_t from, to;
		float dist;
		DVector point;
	};
	std::map<std::tuple<size_t, uint32_t, uint32_t>, std::vector<Candidate>> best;
	const auto &nodes = nav.graph.nodes();
	ULONGLONG start = GetTickCount64();
	size_t points = 0;
	for (size_t g = 0; g < nav.data.objects.size(); ++g) {
		const auto &o = nav.data.objects[g];
		if (!o.has_pos || o.class_name.find("Grapple_t") == std::string::npos)
			continue;
		++points;
		const DVector p = o.pos;
		for (uint32_t a = 0; a < nodes.size(); ++a) {
			DVector q = nodes[a].position;
			float dx = p.x - q.x, dy = p.y - (q.y + 34), dz = p.z - q.z;
			float d = std::sqrt(dx * dx + dy * dy + dz * dz);
			if (d > 4000 || d < 150)
				continue;
			CollisionHit hit;
			if (hits({q.x, q.y + 34, q.z}, p, ray, hit))
				continue;
			// Pull the body center toward the point; it must get within 100 units.
			float ox = p.x - q.x, oy = p.y - q.y, oz = p.z - q.z, ol = std::sqrt(ox * ox + oy * oy + oz * oz);
			DVector hang = {p.x - ox / ol * 75, p.y - oy / ol * 75, p.z - oz / ol * 75};
			hit = {};
			if (hits(q, hang, body, hit)) {
				hang = {q.x + (hang.x - q.x) * static_cast<float>(hit.fraction), q.y + (hang.y - q.y) * static_cast<float>(hit.fraction),
				        q.z + (hang.z - q.z) * static_cast<float>(hit.fraction)};
				float rx = p.x - hang.x, ry = p.y - hang.y, rz = p.z - hang.z;
				if (rx * rx + ry * ry + rz * rz > 100.0f * 100)
					continue;
			}
			hit = {};
			if (!hits(hang, {hang.x, hang.y - 1200, hang.z}, body, hit) || hit.normal.y < 0.76)
				continue;
			float land = hang.y - 1200 * static_cast<float>(hit.fraction);
			if (q.y - land > 450)
				continue;
			uint32_t l = nav.graph.nearest({hang.x, land, hang.z});
			if (l == UINT32_MAX || l == a)
				continue;
			best[{g, nodes[a].component, nodes[l].component}].push_back({a, l, d, p});
		}
	}
	// Components have no links between them. A link into another component is kept only when that
	// component leads to the largest one (itself, or onward by kept links): escapes, never pits. Inside a
	// component a link is a shortcut, kept when the walking route costs over twice the link.
	std::map<uint32_t, uint32_t> count;
	for (auto &n : nodes)
		++count[n.component];
	uint32_t largest = 0;
	for (auto &[c, n] : count)
		if (n > count[largest])
			largest = c;
	std::set<uint32_t> safe = {largest};
	for (bool grew = true; grew;) {
		grew = false;
		for (auto &[key, list] : best)
			if (safe.count(std::get<2>(key)) && safe.insert(std::get<1>(key)).second)
				grew = true;
	}
	auto link_cost = [&](uint32_t from, uint32_t to) {
		auto a = nodes[from].position, b = nodes[to].position;
		return static_cast<float>(std::sqrt((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z))) + 200;
	};
	auto route_cost = [&](uint32_t from, uint32_t to) {
		std::vector<uint32_t> path;
		if (!nav.graph.route(from, to, path))
			return 1e9f;
		float c = 0;
		for (size_t i = 1; i < path.size(); ++i)
			if (auto *e = nav.graph.edge(path[i - 1], path[i]))
				c += e->cost;
		return c;
	};
	std::vector<OpenBlood2::NavigationLinkSpec> links;
	size_t escapes = 0, shortcuts = 0;
	for (auto &[key, list] : best) {
		bool same = std::get<1>(key) == std::get<2>(key);
		if (!same && !safe.count(std::get<2>(key)))
			continue;
		std::sort(list.begin(), list.end(), [](auto &x, auto &y) { return x.dist < y.dist; });
		size_t kept = 0;
		for (size_t i = 0; i < list.size() && i < (same ? 40u : 6u) && kept < (same ? 4u : 6u) && links.size() < 1024;
		     ++i) {
			float cost = link_cost(list[i].from, list[i].to);
			if (same && route_cost(list[i].from, list[i].to) < 2 * cost)
				continue;
			links.push_back({list[i].from, list[i].to, OpenBlood2::NavigationLink::Lift, cost});
			nav.grapple_point[uint64_t(list[i].from) << 32 | list[i].to] = list[i].point;
			++kept;
			++(same ? shortcuts : escapes);
		}
	}
	std::string error;
	if (!links.empty() && !nav.graph.add_links(links, error)) {
		kp_log("nav: grapple links refused: %s", error.c_str());
		nav.grapple_point.clear();
		return;
	}
	const auto &edges = nav.graph.edges();
	for (uint32_t e = 0; e < edges.size(); ++e)
		if (edges[e].kind == OpenBlood2::NavigationLink::Lift)
			nav.grapple_edges.insert(e);
	kp_log("nav: %zu grapple points, %zu links (%zu escapes, %zu shortcuts), %.2f s", points, links.size(), escapes,
	       shortcuts, (GetTickCount64() - start) / 1000.0);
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
	add_grapples(*nav);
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
