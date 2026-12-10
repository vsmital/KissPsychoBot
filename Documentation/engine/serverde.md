# ServerDE (server.dll → object.lto)

Build kpc-3a03f879. All entries `candidate`. RVAs are `server.dll` unless noted.

## Object

`server.dll` `0x23ebc` (`new(0x2e4)`, called from the server-manager init `0x293b7`, result kept at `mgr+0x430` and passed to `ObjectDLLSetup` by `0xbfcc`) builds it; `0x2590b` fills the pointer fields.

| Offset | Content |
|---|---|
| `+0x000` | vtable `0x4273c`, 75 `__thiscall` slots (`ecx` = ServerDE, callee pops): `CSBase` message functions, then the obsolete/C++ part of `ServerDE` |
| `+0x004`..`+0x2d4` | 181 `cdecl` function pointers (Blood 2 order with inserts/removals, below); `+0x9c`, `+0xa0` are never written (NULL) |
| `+0x2d8` | `CommonLT *`: 8-byte object, vtable `0x426f4` (18 slots), `+4` = server mgr. object.lto caches it at `0x16de68` |
| `+0x2dc` | `PhysicsLT *`: 12-byte object, vtable `0x42698` (23 slots), `+4` = 1, `+8` = server mgr. object.lto caches it at `0x16de64`; shell ctor calls slot `+0x50` = `SetGlobalForce(&(0,-1200,0))` |
| `+0x2e0` | server manager (also global `0x4e3d0`, which every implementation reads) |

## Function-pointer fields (cdecl)

Blood 2 order holds; offsets differ by the shifts noted. "uses" = `call [g_pServerDE+off]` sites in object.lto.

| Off | Impl | Name (candidate) | Evidence |
|---|---|---|---|
| `+0x04` | `0x25fab` | `GetGameInfo(void **, DWORD *)` | returns `mgr+0x7c0/0x7c4` |
| `+0x08` | `0x25fd0` | `GetClass(char *)` | strlen + hash lookup in `mgr+0x33c`; 134 uses |
| `+0x0c` | `0x26000` | `GetStaticObject` | string `ServerDE::GetStaticObject` |
| `+0x10` | `0x2607f` | `GetObjectClass(HOBJECT)` | string `ServerDE::GetObjectClass` |
| `+0x14` | `0x260d1` | `IsKindOf(HCLASS, HCLASS)` | walks class parent chain `+4` |
| `+0x18` | `0x26e29` | `CreateObject(HCLASS, ObjectCreateStruct *)` | B2 order; 59 uses |
| `+0x1c` | `0x26ea7` | `CreateObjectProps` | B2 order, `0x1518` stack frame |
| `+0x20` | `0x2706b` | `RemoveObject(HOBJECT)` | B2 order; 51 uses |
| `+0x24` | `0x27084` | `float GetTime()` | `fld [mgr+0x20c]`; 166 uses |
| `+0x28` | `0x27090` | `float GetFrameTime()` | `fld [mgr+0x1f0]` (the value `Update` receives) |
| `+0x2c`/`+0x30` | `0x2709c`/`0x270bd` | `Get/SetServerFlags` | read/write `mgr+0x194` |
| `+0x38` | `0x270f3` | `GetNextPoly` | string (anchor: B2 offset equal up to here) |
| `+0x44`..`+0x4c` | | `Random`, `IntRandom`, `RandomScale` | `rand()` arithmetic |
| `+0x50` | `0x2720a` | `BPrint(fmt, ...)` | vsprintf → `0x2b37f` (builds and sends a message) |
| `+0x54` | `0x27238` | `CPrint(fmt, ...)` | vsprintf → console print `0xc240` |
| `+0x58` | `0x9d9f` | `DebugOut(fmt, ...)` | `OutputDebugStringA` |
| `+0x64`/`+0x68` | | `AddObjectToSky`/`RemoveObjectFromSky` | strings |
| `+0x6c`..`+0x84` | | `FormatString` .. `GetStringData` | B2 order |
| `+0x88`/`+0x8c` | `0x260fc`/`0x2618e` | `Get/SetPortalFlags` | string `ServerDE::GetPortalFlags` |
| `+0x90` | `0x20345` | `bool IntersectSegment(IntersectQuery *, IntersectInfo *)` | world `mgr+0x19c`; 51 uses |
| `+0x94` | `0x261a5` | `bool CastRay(IntersectQuery *, IntersectInfo *)` | normalises query `+0x18` (direction), steps from `+0` |
| `+0x98` | `0x20380` | `GetPointAreas(DVector *)` | B2 order |
| `+0x9c`, `+0xa0` | NULL | (`GetBoxIntersecters` + one unknown) | not written by `0x2590b` |
| `+0xa4` | `0x23a5b` | `GetPointShade(DVector *, DVector *)` | `CommonLT` slot `+0x20` calls it |
| `+0xa8` | `0x26218` | `ObjectList *FindNamedObjects(char *)` | name hash lookup; followed by `+0xb4` at call sites |
| `+0xac` | `0x262b4` | `ObjectList *FindObjectsTouchingSphere(DVector *, float)` | B2 order (+4 shift); 14 uses |
| `+0xb0` | `0x2647d` | `FindObjectsTouchingCone` | B2 order |
| `+0xb4` | `0x25547` | `RelinquishList(ObjectList *)` | returns links to free list `mgr+0x4d4`; 36 uses |
| `+0xb8`..`+0xc0` | | `CreateObjectList`, `AddObjectToList`, `RemoveObjectFromList` | list pools `mgr+0x4a0`, `+0x4bc` |
| `+0xc4` | `0x27427` | `AttachClient` | B2 order |
| `+0xc8` | `0x2747e` | `DetachClient` | string |
| `+0xcc` | `0x274c9` | `HCLIENT GetNextClient(HCLIENT)` | walks client list `mgr+0x2f8` (count `+0x2f4`) |
| `+0xd0` | `0x274ff` | `GetNextClientRef(HCLIENTREF)` | list `mgr+0x400`; object.lto `0xfe0f4` passes 0 |
| `+0xd4`..`+0xdc` | | `GetClientRefInfoFlags`, `GetClientRefName`, `GetClientRefObject` | ref `+0xc`, `+0x12`, `+0x10` |
| `+0xe0` | `0x2757f` | `DWORD GetClientID(HCLIENT)` | `movzx [client+0x2ac]`, -1 if NULL |
| `+0xe4` | `0x27593` | `bool GetClientName(HCLIENT, char *, int)` | strncpy from `[client+0x2bc]`; object.lto `0xfe0e6` passes `(c, buf, 0x63)` |
| `+0xe8` | `0x275b9` | `SetClientInfoFlags(HCLIENT, DWORD)` | sets bits in `client+0x2b8` |
| `+0xec` | `0x27607` | `DWORD GetClientInfoFlags(HCLIENT)` | maps `client+0x2b8` bits 2/0x40/4/8/0x10 → 1/2/4/8/0x10 |
| `+0xf0` | `0x2763f` | `SetClientUserData(HCLIENT, void *)` | `client+0x2a8`; object.lto `0xfdfdb` |
| `+0xf4` | `0x27652` | `void *GetClientUserData(HCLIENT)` | `client+0x2a8`; object.lto `0xfeffe` |
| `+0xf8` | `0x27662` | `KickClient(HCLIENT)` | `0x1e94b`, "Removing client, id %d, leaving %d." |
| `+0xfc` | `0x2767b` | `SetClientViewPos(HCLIENT, DVector *)` | string |
| `+0x100`..`+0x128` | `0x26a65`.. | `GetPropString` .. `DoesPropExist` | prop-type checks 0..6; the 5 B2 console pointers are absent here (moved to `CommonLT`) |
| `+0x12c` | `0x26e09` | `HOBJECT ObjectToHandle(BaseClass *)` | returns `obj+8` |
| `+0x130` | `0x26e16` | `BaseClass *HandleToObject(HOBJECT)` | `[[h+0x13c]+0x20]`; 62 uses |
| `+0x134` | `0x276cd` | `bool IsCommandOn(HCLIENT, int)` | command byte array in the client record |
| `+0x138`..`+0x16c` | | `GetRotationVectorsFromMatrix` .. `SetupRotationAroundPoint` | B2 order (-0x10 shift); `+0x144/148/14c` `EulerRotateX/Y/Z` |
| `+0x170` | `0x28eb0` | `Parse` | 5 args forwarded |
| `+0x174`..`+0x180` | | `PlaySound`, `GetSoundDuration`, `IsSoundDone`, `KillSound` | string `ServerDE::GetSoundDuration` |
| `+0x184`/`+0x188` | | `CreateInterObjectLink`/`BreakInterObjectLink` | string |
| `+0x18c`..`+0x194` | | `CreateAttachment`, `RemoveAttachment`, `FindAttachment` | strings |
| `+0x198`/`+0x19c` | | `GetObjectColor`/`SetObjectColor` | bytes `obj+0x38..0x3b` |
| `+0x1a0` | `0x27f6f` | `DWORD GetObjectUserFlags(HOBJECT)` | `obj+0x34` |
| `+0x1a4` | `0x27f89` | `SetObjectUserFlags` | string |
| `+0x1a8`/`+0x1ac` | `0x27f7c`/`0x2802e` | KPC: `Get/SetObjectUserFlags2` | `obj+0x30`; string `ServerDE::SetObjectUserFlags2` |
| `+0x1b0`, `+0x1b4` | `0x11cf5`, `0x11d03` | KPC: unknown | `+0x1b4` returns 0 |
| `+0x1b8`/`+0x1bc` | | `GetNextObject`/`GetNextInactiveObject` | object list `mgr+0x3f0` |
| `+0x1c0` | `0x2811c` | `char *GetObjectName(HOBJECT)` | default `""` |
| `+0x1c4` | `0x28142` | `SetNextUpdate(HOBJECT, float)` | `[h+0x13c]+0x10`; 84 uses |
| `+0x1c8`/`+0x1cc` | | `SetDeactivationTime`, `PingObjects` | B2 order |
| `+0x1d0` | `0x281e2` | `void GetObjectPos(HOBJECT, DVector *)` | copies `obj+0x40..0x48`; 303 uses |
| `+0x1d4` | `0x28213` | `void SetObjectPos(HOBJECT, DVector *)` | `0x2c4b2(mgr, h, pos, 0xf)` |
| `+0x1d8`/`+0x1dc` | | `ScaleObject`/`GetObjectScale` | string, `obj+0x5c` |
| `+0x1e0` | `0x2869e` | `TeleportObject(HOBJECT, DVector *)` | string; calls `SetObjectPos` |
| `+0x1e4` | `0x276fa` | `GetLastCollision` | string |
| `+0x1e8` | `0x28496` | `GetObjectRotation(HOBJECT, DRotation *)` | string; `obj+0x4c` |
| `+0x1ec` | `0x28505` | `SetObjectRotation(HOBJECT, DRotation *)` | string; `0x28518(h, r, 1)` |
| `+0x1f0` | `0x28607` | `RotateObject(HOBJECT, DRotation *)` | `0x28518(h, r, 0)` |
| `+0x1f4` | `0x287af` | `TiltToPlane` | B2 order |
| `+0x1f8`/`+0x1fc` | `0x28233`/`0x28242` | `Get/SetObjectFlags` | `obj+0x28` |
| `+0x200`/`+0x204` | | KPC: `Get/SetObjectFlags2` | `obj+0x2c` |
| `+0x208`..`+0x210` | | KPC: model queries | model type 2/9, `obj+0x140` |
| `+0x214`/`+0x218` | | `SetObjectState`/`GetObjectState` | state 1/2/3 → `0x8/0x10/0x20` |
| `+0x21c`..`+0x23c` | | `Set/GetBlockingPriority`, `ClipSprite`, 2 KPC sprite slots, `Get/SetLightColor`, `Get/SetLightRadius` | `obj+0x77`; light type 4 `obj+0x140` |
| `+0x240`..`+0x294` | | model nodes/animation: `GetModelCommandString` `+0x248`, `GetModelNodeHideStatus` `+0x250`, `GetAnimIndex` `+0x25c`, `SetModelAnimation` `+0x270`, `GetModelAnimation` `+0x274`, `ResetModelAnimation` `+0x278`, `SetModelLooping` `+0x280`, `SetModelFilenames`=`SetObjectFilenames` `+0x28c/+0x290`, `GetModelFrameBox` `+0x294`; 4 KPC slots `+0x260`..`+0x26c` | strings |
| `+0x298`..`+0x2a0` | | `GetContainerCode`, `GetObjectContainers`, `GetContainedObjects` | B2 order |
| `+0x2a4` | `0x28fa7` | `DWORD GetPointContainers(DVector *, HOBJECT *, DWORD)` | 3 args, world tree `mgr+0x19c` |
| `+0x2a8`..`+0x2d0` | | `SaveObjects`, `RestoreObjects`, `LoadWorld`, `RunWorld`, (KPC `+0x2b8`), `UpdateSessionName`, `GetSessionName`, `SendToServerApp`, `GetTcpIpAddress`, `GetFileList`, `FreeFileList` | strings |
| `+0x2d4` | `0x29121` | KPC: `GetWorldInfoString` | string |

## vtable `0x4273c` (thiscall, `ecx` = ServerDE)

| Slot | Name (candidate) | Evidence |
|---|---|---|
| `+0x00` | `HMESSAGEWRITE StartHMessageWrite()` | allocs from mgr |
| `+0x04`..`+0x3c` | `WriteToMessageFloat, Byte, Word, DWord, String, Vector, CompVector, CompPosition, Rotation, HString, HMessageWrite, HMessageRead, FormattedHString, Object, LoadSaveMessageObject` | strings `CSBase::WriteToMessage*` (B2 `CSBase` order) |
| `+0x40`..`+0x7c` | `ReadFromMessageFloat, Byte, Word, DWord, String, Vector, CompVector, CompPosition, Rotation, Object, HString, LoadSaveMessageObject, HMessageRead`, `EndHMessageRead`, `EndHMessageWrite`, `ResetRead` | strings `CSBase::ReadFromMessage*` (`+0x50` mislabelled "Word" in its error string; returns `""` default) |
| `+0x80` | destructor | |
| `+0x84`..`+0x8c` | `GetWorldObject`, `GetGlobalForce`, `SetGlobalForce` | strings |
| `+0x90`..`+0x98` | KPC: `ThreadLoadFile`, `UnloadFile`, `GetWorldBox` | strings |
| `+0x9c`, `+0xa0` | `StartSpecialEffectMessage`, `StartInstantSpecialEffectMessage` | strings |
| `+0xa4` | `HMESSAGEWRITE StartMessageToObject(BaseClass *sender, HOBJECT to, DWORD id)` | string |
| `+0xa8` | `StartMessageToServer` | string |
| `+0xac` | `HMESSAGEWRITE StartMessage(HCLIENT to, BYTE id)` | `0x24faf`: stores client `+0x10`, id `+0x1c`; `ret 8`; 43 uses |
| `+0xb0` | `EndMessage2(HMESSAGEWRITE, DWORD flags)` | string |
| `+0xb4` | `EndMessage(HMESSAGEWRITE)` | `0x25244`: `EndMessage2(msg, 0x80)`; 58 uses |
| `+0xb8`..`+0xc8` | `SetObjectSFXMessage`, `SendToObject(LMessage &, id, sender, to, flags)`, `SendToServer`, `SendToClient`, `SendSFXMessage` | strings; `+0xbc` `ret 0x14` |
| `+0xcc` | `GetClientPing(HCLIENT, float *)` | `0x246f3`, strings `ServerDE::GetClientPing`; `[client+0x2c0]+0x8c` |
| `+0xd0`/`+0xd4` | `GetRotationVectors`, `SetupEuler` | strings; 30 uses of `+0xd0` |
| `+0xd8`..`+0xf0` | `Get/SetObjectMass`, `Get/SetForceIgnoreLimit`, `SetFrictionCoefficient`, `MoveObject(HOBJECT, DVector *)`, `GetStandingOn` | forward to PhysicsLT `+0x20,+0x24,+0x8,+0xc,+0x4,+0x40(…,0),+0x44` |
| `+0xf4`, `+0xf8` | KPC: unknown (`mgr+0x784` list call; `0x4d944` string copy) | |
| `+0xfc`/`+0x100` | KPC: `GetNetFlags`/`SetNetFlags` | strings |
| `+0x104` | `GetObjectDims(HOBJECT, DVector *, ?)` | PhysicsLT `+0x28`, 3 stack args |
| `+0x108`/`+0x10c` | `SetObjectDims`/`SetObjectDims2` | PhysicsLT `+0x2c` with flags 0/1 |
| `+0x110`/`+0x114` | `GetVelocity`/`SetVelocity(HOBJECT, DVector *)` | PhysicsLT `+0x10`/`+0x14`; 21/40 uses |
| `+0x118`/`+0x11c` | `Get/SetAcceleration` | PhysicsLT `+0x18`/`+0x1c` |
| `+0x120`/`+0x124` | `GetModelAnimUserDims`, `GetPolyTextureFlags` | CommonLT `+0xc`, `+0x24` |
| `+0x128` | KPC: `OpenFile` | string |

## CommonLT `0x426f4` / PhysicsLT `0x42698` (thiscall)

| Slot | CommonLT | PhysicsLT |
|---|---|---|
| `+0x00` | destructor | `GetFrictionCoefficient` |
| `+0x04` | `Parse` | `SetFrictionCoefficient` |
| `+0x08`/`+0x0c` | `GetObjectType`, `GetModelAnimUserDims` | `Get/SetForceIgnoreLimit` |
| `+0x10`/`+0x14` | `GetRotationVectors`, `SetupEuler` | `GetVelocity`, `SetVelocity` (`ServerDE::SetVelocity`) |
| `+0x18`/`+0x1c` | `CreateMessage(LMessage *&)`, `GetPointStatus` | `Get/SetAcceleration` |
| `+0x20`/`+0x24` | `GetPointShade`, `GetPolyTextureFlags` | `Get/SetObjectMass` |
| `+0x28` | `RunGameConString(char *)` (`0x245f8` → console exec `0x4d62`, state `mgr+0x7c8`) | `GetObjectDims` |
| `+0x2c`/`+0x30` | `SetGameConVar`-like (3 and 2 args, `0x5199`) | `SetObjectDims` (string), KPC clip flags |
| `+0x34` | `HCONVAR GetGameConVar(char *)` (`0x2468a` → var lookup `0x54e9`; object.lto `0xd6c70` passes `"GibDetail"`) | KPC clip flags |
| `+0x38`/`+0x3c` | `float GetVarValueFloat(HCONVAR)` (`+0x18`), `char *GetVarValueString(HCONVAR)` (`+0x14`) | KPC clip/stopping flags |
| `+0x40` | stub | `MoveObject(HOBJECT, DVector *, flags)` (string `ServerDE::MoveObject`) |
| `+0x44` | stub | `GetStandingOn` |
| `+0x48`..`+0x58` | | `GetWorldObject` (`mgr+0x348`), `GetGlobalForce` (`mgr+0x1bc`), `SetGlobalForce` (`mgr+0x1a8`), 2 unknown |

## Client record (HCLIENT) offsets seen here

`+0x04` next link (node `+8` = client), `+0x2a0` command-array index, `+0x2a8` user data, `+0x2ac` client ID (word), `+0x2b8` info flags, `+0x2bc` name `char *`, `+0x2c0` connection (`+0x8c` ping float).

Addresses and their status: [symbols.md](symbols.md).
