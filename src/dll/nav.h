// The current world's collision and navigation graph, built in the background when a world loads.
#pragma once
#include "nav/kpcworld.h"
#undef near // windows.h defines near/far as nothing; NavigationGraph has a near()
#undef far
#include "nav/navigation.h"
#include <memory>
#include <unordered_map>
#include <unordered_set>

struct KpNav {
	std::string world;
	kpc::World data;
	OpenBlood2::CollisionWorld collision;
	OpenBlood2::NavigationGraph graph;
	OpenBlood2::NavigationAgent agent;
	uint32_t largest = 0; // component id of the largest component
	// Solid models (CModel, CModelDeco with "solid") are not in the collision: links into a node beside one
	// are blocked, and items on or beside one are skipped.
	std::unordered_set<uint32_t> solid_edges;
	std::vector<bool> item_blocked; // by object index
	// Grapple links (graph kind Lift: the DM maps have no lifts): from a node that sees a grapple point to
	// the node below the hang spot (items.md, Grapple). Point by (from << 32 | to); edge indices.
	std::unordered_map<uint64_t, DVector> grapple_point;
	std::unordered_set<uint32_t> grapple_edges;
};

// Player body (movement.md): box (-20,-46,-20)..(20,46,20) around the origin, crouched top +14.
constexpr float kBodyHalfX = 20.0f, kBodyHalfY = 46.0f, kStepHeight = 23.0f;
constexpr float kRunSpeed = 400.0f, kJumpSpeed = 380.0f, kGravity = 1200.0f;

void kp_nav_world_loaded(const char *name); // "worlds/deathmatch/PM01"
std::shared_ptr<const KpNav> kp_nav();      // null until the current world's graph is ready
