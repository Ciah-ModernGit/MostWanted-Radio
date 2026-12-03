import json
import math
import os
from typing import Any, Dict, List, Optional, Tuple

from shm_client import (
    MW_NOS_ACTIVE,
    MW_NOS_COOLDOWN_DELAY,
    MW_NOS_FULL,
    MW_NOS_NONE,
    MW_NOS_RECHARGING,
    TelemetrySnapshot,
    TrackSnap,
)

CAR_MODEL_NAMES: Dict[str, str] = {
    "bmwm3gtre46": "BMW M3 GTR",
    "bmwm3gtr": "BMW M3 GTR Street",
    "gallardo": "Lamborghini Gallardo",
    "murcielago": "Lamborghini Murcielago",
    "carreragt": "Porsche Carrera GT",
    "911turbo": "Porsche 911 Turbo S",
    "911gt2": "Porsche 911 GT2",
    "997s": "Porsche 911 Carrera S",
    "caymans": "Porsche Cayman S",
    "slr": "Mercedes-Benz SLR McLaren",
    "sl500": "Mercedes-Benz SL 500",
    "sl65": "Mercedes-Benz SL 65 AMG",
    "clk500": "Mercedes-Benz CLK 500",
    "fordgt": "Ford GT",
    "mustanggt": "Ford Mustang GT",
    "corvette": "Chevrolet Corvette C6",
    "corvettec6r": "Chevrolet Corvette C6.R",
    "cobaltss": "Chevrolet Cobalt SS",
    "camaro": "Chevrolet Camaro SS",
    "viper": "Dodge Viper SRT-10",
    "supra": "Toyota Supra",
    "rx8": "Mazda RX-8",
    "rx7": "Mazda RX-7",
    "lancerevo8": "Mitsubishi Lancer Evolution VIII",
    "eclipsegt": "Mitsubishi Eclipse GT",
    "imprezawrx": "Subaru Impreza WRX STi",
    "gto": "Pontiac GTO",
    "monaro": "Vauxhall Monaro VXR",
    "db9": "Aston Martin DB9",
    "elise": "Lotus Elise",
    "golfgti": "Volkswagen Golf GTI",
    "a4": "Audi A4 3.2 FSI quattro",
    "a3": "Audi A3 3.2 quattro",
    "tt": "Audi TT 3.2 quattro",
    "clio": "Renault Clio V6",
    "punto": "Fiat Punto",
    "cts": "Cadillac CTS",
    "is300": "Lexus IS 300",
    "copmidsize": "Rockport Civic Cruiser",
    "copghost": "Undercover Civic Cruiser",
    "copgtoghost": "Undercover GTO Interceptor",
    "copheavysuv": "Heavy Rhino SUV",
    "copsporthench": "Federal Corvette Cruiser",
    "copsportghost": "Undercover Federal Corvette",
    "copcross": "Cross Corvette C6",
}

_UPGRADE_TIERS = ("Stock", "Street", "Pro", "Super Pro", "Ultimate")
_TIRE_DMG_LABELS = ("OK", "Punctured", "Blown")
_WHEEL_LABELS = ("Front-Left", "Front-Right", "Rear-Left", "Rear-Right")


def format_car_model(raw_model: str) -> str:
    cleaned = (raw_model or "").strip()
    if not cleaned:
        return "Unknown Vehicle"
    low = cleaned.lower()
    if low in CAR_MODEL_NAMES:
        return CAR_MODEL_NAMES[low]
    return cleaned.replace("_", " ").upper()


def _format_upgrade_tier(level: int, junkman: bool = False) -> str:
    idx = max(0, min(len(_UPGRADE_TIERS) - 1, int(level)))
    label = _UPGRADE_TIERS[idx]
    return f"{label} + Junkman" if junkman else label


def _format_vehicle_profile(
    car_model: str,
    rim_name: str,
    upgrades: Optional[Dict[str, int]],
    junkman_mask: int,
    tire_damage: Tuple[int, ...],
    blown_tires: int,
) -> Dict[str, Any]:
    up = upgrades or {}
    tires_lvl = int(up.get("tires", 0))
    tires_jm = bool(junkman_mask & 1)
    slots = ("tires", "brakes", "chassis", "transmission", "engine", "induction", "nos")
    upgrades_pretty = {
        slot: _format_upgrade_tier(up.get(slot, 0), bool(junkman_mask & (1 << idx)))
        for idx, slot in enumerate(slots)
    }
    wheel_states = {}
    for w_idx, w_name in enumerate(_WHEEL_LABELS):
        dmg = int(tire_damage[w_idx]) if w_idx < len(tire_damage) else 0
        wheel_states[w_name] = _TIRE_DMG_LABELS[max(0, min(2, dmg))]

    return {
        "car_model_id": car_model or "",
        "car_model": format_car_model(car_model),
        "tire_tier": _format_upgrade_tier(tires_lvl, tires_jm),
        "rim_name": rim_name or "Stock",
        "blown_tires": int(blown_tires),
        "wheel_conditions": wheel_states,
        "upgrades": upgrades_pretty,
        "junkman_parts": [slot for idx, slot in enumerate(slots) if junkman_mask & (1 << idx)],
    }

_MAP_PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), "rockport_map.json")


def load_rockport_map() -> Dict[str, Any]:
    try:
        with open(_MAP_PATH, "r", encoding="utf-8") as f:
            return json.load(f)
    except Exception:
        return {"districts": [], "tactical_spots": []}


_ROCKPORT_DATA = load_rockport_map()


def _dist2d(a: Tuple[float, float, float], b: Tuple[float, float, float]) -> float:
    return math.hypot(a[0] - b[0], a[2] - b[2])


def _dist3d(a: Tuple[float, float, float], b: Tuple[float, float, float]) -> float:
    return math.sqrt((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2)


def _bearing_info(
    player_pos: Tuple[float, float, float],
    player_fwd: Tuple[float, float, float],
    target_pos: Tuple[float, float, float],
) -> Dict[str, Any]:
    dx = target_pos[0] - player_pos[0]
    dz = target_pos[2] - player_pos[2]
    horiz_dist = math.hypot(dx, dz)
    fx, fz = player_fwd[0], player_fwd[2]
    f_len = math.hypot(fx, fz)
    if f_len < 1e-4 or horiz_dist < 1e-4:
        return {"clock": 12, "relative_dir_en": "ahead", "relative_dir_id": "di depan", "dot_fwd": 1.0}
    fx /= f_len
    fz /= f_len
    ux = dx / horiz_dist
    uz = dz / horiz_dist

    dot_fwd = max(-1.0, min(1.0, fx * ux + fz * uz))
    # 2D cross product (right-hand / left-right in XZ)
    cross = fx * uz - fz * ux
    angle_deg = math.degrees(math.atan2(cross, dot_fwd))
    if angle_deg < 0:
        angle_deg += 360.0
    clock = int((angle_deg + 15.0) // 30.0) % 12
    if clock == 0:
        clock = 12

    if dot_fwd >= 0.7:
        rel_en, rel_id = "directly ahead", "tepat di depan"
    elif dot_fwd <= -0.7:
        rel_en, rel_id = "directly behind", "tepat di belakang"
    elif cross >= 0:
        if dot_fwd >= 0:
            rel_en, rel_id = "ahead to your right", "di depan kanan"
        else:
            rel_en, rel_id = "behind to your right", "di belakang kanan"
    else:
        if dot_fwd >= 0:
            rel_en, rel_id = "ahead to your left", "di depan kiri"
        else:
            rel_en, rel_id = "behind to your left", "di belakang kiri"

    return {
        "clock": clock,
        "relative_dir_en": rel_en,
        "relative_dir_id": rel_id,
        "turn_en": (
            "straight ahead" if dot_fwd >= 0.85 else
            "make a U-turn" if dot_fwd <= -0.75 else
            ("bear right" if dot_fwd >= 0.25 else "turn right") if cross >= 0 else
            ("bear left" if dot_fwd >= 0.25 else "turn left")
        ),
        "turn_id": (
            "lurus terus" if dot_fwd >= 0.85 else
            "putar balik" if dot_fwd <= -0.75 else
            ("serong kanan" if dot_fwd >= 0.25 else "belok kanan") if cross >= 0 else
            ("serong kiri" if dot_fwd >= 0.25 else "belok kiri")
        ),
        "dot_fwd": round(dot_fwd, 3),
    }


def analyze_player_finances(snap: Optional[TelemetrySnapshot]) -> Dict[str, Any]:
    if snap is None:
        return {"status": "no_telemetry"}
    district = infer_district(snap.pos, snap.district_name)["name"] if snap.in_game else "menu_or_safehouse"
    return {
        "status": "ok",
        "in_game": snap.in_game,
        "cash": snap.cash,
        "cash_formatted": f"${snap.cash:,}",
        "bounty": snap.bounty,
        "bounty_formatted": f"{snap.bounty:,}",
        "heat_level": round(snap.heat_level, 2),
        "in_pursuit": snap.in_pursuit,
        "district": district,
        "speed_kmh": round(snap.speed_kmh, 1),
    }


def infer_district(pos: Tuple[float, float, float], fallback_name: str = "") -> Dict[str, Any]:
    if fallback_name:
        return {"name": fallback_name, "source": "game"}
    best = None
    best_d = 1e9
    for d in _ROCKPORT_DATA.get("districts", []):
        c = tuple(d["center"])
        dist = _dist2d(pos, (c[0], c[1], c[2]))
        if dist < best_d:
            best_d = dist
            best = d
    if best is None:
        return {"name": "Rockport City", "source": "default"}
    return {
        "name": best["name"],
        "distance_to_center_m": round(best_d, 1),
        "description_en": best.get("description_en", ""),
        "description_id": best.get("description_id", ""),
        "source": "map_zone",
    }


def analyze_race(snap: Optional[TelemetrySnapshot]) -> Dict[str, Any]:
    if snap is None or not snap.in_game:
        return {"status": "not_in_game", "in_race": False}
    if not snap.in_race or not snap.racers:
        return {
            "status": "freeroam_no_active_race",
            "in_race": False,
            "player_speed_kmh": round(snap.speed_kmh, 1),
            "district": infer_district(snap.pos, snap.district_name)["name"],
        }

    player_racer = next((r for r in snap.racers if r.is_player), None)
    player_rank = snap.player_rank or (player_racer.rank if player_racer else 0)

    rivals = [r for r in snap.racers if not r.is_player]
    ahead_by_rank = sorted(
        [r for r in rivals if player_rank > 0 and 0 < r.rank < player_rank],
        key=lambda r: player_rank - r.rank,
    )
    behind_by_rank = sorted(
        [r for r in rivals if player_rank > 0 and r.rank > player_rank],
        key=lambda r: r.rank - player_rank,
    )

    # Geometric fallback if ranks are tied/0
    ahead_geom = sorted([r for r in rivals if r.signed_ahead_m > 0], key=lambda r: r.dist_3d)
    behind_geom = sorted([r for r in rivals if r.signed_ahead_m <= 0], key=lambda r: r.dist_3d)

    nearest_ahead = ahead_by_rank[0] if ahead_by_rank else (ahead_geom[0] if ahead_geom else None)
    nearest_behind = behind_by_rank[0] if behind_by_rank else (behind_geom[0] if behind_geom else None)

    def _fmt_rival(r):
        if r is None:
            return None
        bearing = _bearing_info(snap.pos, snap.fwd, r.pos)
        closing_kmh = round(snap.speed_kmh - r.speed_kmh, 1)
        veh = _format_vehicle_profile(
            r.car_model, r.rim_name, r.upgrades, r.junkman_mask, r.tire_damage, r.blown_tires
        )
        return {
            "name": r.name,
            "rank": r.rank,
            "distance_m": round(r.dist_3d, 1),
            "signed_ahead_m": round(r.signed_ahead_m, 1),
            "speed_kmh": round(r.speed_kmh, 1),
            "player_closing_kmh": closing_kmh,
            "clock_bearing": bearing["clock"],
            "direction_en": bearing["relative_dir_en"],
            "direction_id": bearing["relative_dir_id"],
            "car_model": veh["car_model"],
            "tire_tier": veh["tire_tier"],
            "rim_name": veh["rim_name"],
            "blown_tires": veh["blown_tires"],
        }

    ordered_all = sorted(
        snap.racers,
        key=lambda r: (r.rank if r.rank > 0 else 99, -r.signed_ahead_m),
    )
    standings = []
    for r in ordered_all:
        veh = _format_vehicle_profile(
            r.car_model, r.rim_name, r.upgrades, r.junkman_mask, r.tire_damage, r.blown_tires
        )
        standings.append({
            "rank": r.rank,
            "name": r.name,
            "is_player": r.is_player,
            "distance_m": round(r.dist_3d, 1),
            "signed_ahead_m": round(r.signed_ahead_m, 1),
            "speed_kmh": round(r.speed_kmh, 1),
            "car_model": veh["car_model"],
            "tire_tier": veh["tire_tier"],
            "rim_name": veh["rim_name"],
            "blown_tires": veh["blown_tires"],
        })
    leader_p1 = next((s for s in standings if s["rank"] == 1), None)
    if leader_p1 is None and standings:
        leader_p1 = standings[0]

    return {
        "status": "ok",
        "in_race": True,
        "player_rank": player_rank,
        "total_racers": len(snap.racers),
        "player_speed_kmh": round(snap.speed_kmh, 1),
        "leader_p1": leader_p1,
        "rival_ahead": _fmt_rival(nearest_ahead),
        "rival_behind": _fmt_rival(nearest_behind),
        "slipstream": {
            "active": snap.slipstream_active > 0,
            "mode": "slingshot" if snap.slipstream_active == 2 else ("drafting" if snap.slipstream_active == 1 else "none"),
            "target": snap.slipstream_target or None,
            "charge_pct": int(round(max(0.0, min(1.0, snap.slipstream_charge)) * 100.0)),
            "dist_m": round(snap.slipstream_dist_m, 1),
        },
        "standings": standings,
        "all_rivals": [_fmt_rival(r) for r in sorted(rivals, key=lambda x: (x.rank if x.rank > 0 else 99, x.dist_3d))],
    }


def analyze_nitro(snap: Optional[TelemetrySnapshot]) -> Dict[str, Any]:
    if snap is None or not snap.in_game:
        return {"status": "not_in_game", "has_nos": False}

    state_map = {
        MW_NOS_NONE: "none",
        MW_NOS_FULL: "full",
        MW_NOS_ACTIVE: "active_firing",
        MW_NOS_RECHARGING: "recharging",
        MW_NOS_COOLDOWN_DELAY: "cooldown_delay",
    }
    state_name = state_map.get(snap.nos_state, "unknown")
    pct = round(snap.nos_capacity * 100.0, 1)

    if not snap.has_nos:
        return {
            "status": "ok",
            "has_nos": False,
            "nos_percent": 0.0,
            "nos_state": "none",
            "speed_kmh": round(snap.speed_kmh, 1),
            "gear": snap.gear,
        }

    eta_sec: Optional[float]
    if snap.nos_state == MW_NOS_FULL:
        eta_sec = 0.0
    elif snap.nos_state == MW_NOS_RECHARGING and snap.nos_eta_full_sec >= 0.0:
        eta_sec = round(snap.nos_eta_full_sec, 1)
    else:
        eta_sec = None

    return {
        "status": "ok",
        "has_nos": True,
        "nos_percent": pct,
        "nos_active": snap.nos_active,
        "nos_state": state_name,
        "recharge_rate_pct_per_sec": round(snap.nos_recharge_rate * 100.0, 2),
        "estimated_seconds_to_full": eta_sec,
        "speed_kmh": round(snap.speed_kmh, 1),
        "gear": snap.gear,
        "cash": snap.cash,
        "bounty": snap.bounty,
    }


def analyze_pursuit_and_escape(
    snap: Optional[TelemetrySnapshot],
    preference: str = "auto",
) -> Dict[str, Any]:
    if snap is None or not snap.in_game:
        return {"status": "not_in_game", "in_pursuit": False}

    district = infer_district(snap.pos, snap.district_name)
    cops_sorted = sorted(snap.cops, key=lambda c: c.dist_m)
    closest_cop = None
    if cops_sorted:
        c0 = cops_sorted[0]
        cb = _bearing_info(snap.pos, snap.fwd, c0.pos)
        closest_cop = {
            "distance_m": round(c0.dist_m, 1),
            "is_heli": c0.is_heli,
            "clock_bearing": cb["clock"],
            "direction_en": cb["relative_dir_en"],
            "direction_id": cb["relative_dir_id"],
        }

    rbs_sorted = sorted(snap.roadblocks, key=lambda r: r.dist_m)
    roadblocks_summary = []
    for rb in rbs_sorted[:3]:
        b = _bearing_info(snap.pos, snap.fwd, rb.pos)
        roadblocks_summary.append({
            "distance_m": round(rb.dist_m, 1),
            "clock_bearing": b["clock"],
            "direction_en": b["relative_dir_en"],
            "direction_id": b["relative_dir_id"],
            "in_front_cone": b["dot_fwd"] > 0.35,
        })

    # Determine desired tactical target type
    want_type = preference
    if preference == "auto":
        if snap.is_evading or (snap.in_pursuit and snap.cop_count == 0):
            want_type = "hiding_spot"
        else:
            want_type = "pursuit_breaker"

    spots = _ROCKPORT_DATA.get("tactical_spots", [])
    scored_spots: List[Tuple[float, Dict[str, Any]]] = []

    for spot in spots:
        spos = (float(spot["pos"][0]), float(spot["pos"][1]), float(spot["pos"][2]))
        dist_m = _dist2d(snap.pos, spos)
        bearing = _bearing_info(snap.pos, snap.fwd, spos)

        # Penalize spots blocked by roadblocks or surrounded by cops
        min_cop_to_spot = min((_dist2d(c.pos, spos) for c in snap.cops), default=1200.0)
        min_rb_to_spot = min((_dist2d(rb.pos, spos) for rb in snap.roadblocks), default=1200.0)

        score = 0.0
        if spot["type"] == want_type:
            score += 400.0
        # Prefer closer spots
        score -= dist_m * 0.25
        # Prefer spots roughly ahead of current heading
        score += bearing["dot_fwd"] * 180.0
        # Prefer spots far from cops & roadblocks
        score += min(min_cop_to_spot, 600.0) * 0.35
        if min_rb_to_spot < 140.0:
            score -= 350.0

        scored_spots.append((
            score,
            {
                "id": spot["id"],
                "type": spot["type"],
                "name": spot["name"],
                "district": spot["district"],
                "pos": list(spos),
                "distance_m": round(dist_m, 1),
                "clock_bearing": bearing["clock"],
                "direction_en": bearing["relative_dir_en"],
                "direction_id": bearing["relative_dir_id"],
                "turn_en": bearing["turn_en"],
                "turn_id": bearing["turn_id"],
                "nearest_cop_to_spot_m": round(min_cop_to_spot, 1),
                "tip_en": spot.get("tip_en", ""),
                "tip_id": spot.get("tip_id", ""),
                "source": "rockport_landmark",
            },
        ))

    scored_spots.sort(key=lambda x: x[0], reverse=True)
    top_candidates = [item[1] for item in scored_spots[:3]]

    # Also compute a dynamic cop-free escape vector waypoint (450m along safest angle)
    best_escape_wp = _compute_dynamic_escape_waypoint(snap)
    if top_candidates and top_candidates[0]["distance_m"] <= 950.0:
        best_gps_target = top_candidates[0]
    else:
        best_gps_target = best_escape_wp

    return {
        "status": "ok",
        "in_pursuit": snap.in_pursuit,
        "heat_level": round(snap.heat_level, 2),
        "is_evading": snap.is_evading,
        "cash": snap.cash,
        "bounty": snap.bounty,
        "cop_count": snap.cop_count,
        "heli_present": snap.heli_present,
        "closest_cop": closest_cop,
        "roadblocks": roadblocks_summary,
        "current_district": district["name"],
        "tactical_mode": want_type,
        "best_gps_target": best_gps_target,
        "recommended_spots": top_candidates,
        "dynamic_safe_vector": best_escape_wp,
    }


def _compute_dynamic_escape_waypoint(snap: TelemetrySnapshot) -> Dict[str, Any]:
    px, py, pz = snap.pos
    fx, fz = snap.fwd[0], snap.fwd[2]
    f_len = math.hypot(fx, fz)
    if f_len < 1e-4:
        fx, fz = 0.0, 1.0
    else:
        fx /= f_len
        fz /= f_len

    best_score = -1e9
    best_target = (px + fx * 450.0, py, pz + fz * 450.0)
    best_bearing: Dict[str, Any] = {"clock": 12, "relative_dir_en": "ahead", "relative_dir_id": "di depan"}

    # Sample 12 radial headings (30 deg apart) at 450m radius
    for k in range(12):
        ang = math.radians(k * 30.0)
        ux = math.sin(ang)
        uz = math.cos(ang)
        cand = (px + ux * 450.0, py, pz + uz * 450.0)

        dot_fwd = ux * fx + uz * fz
        min_cop_d = min((_dist2d(c.pos, cand) for c in snap.cops), default=800.0)
        min_rb_d = min((_dist2d(rb.pos, cand) for rb in snap.roadblocks), default=800.0)

        # Penalize driving directly into a close roadblock
        rb_penalty = 0.0
        for rb in snap.roadblocks:
            if rb.dist_m < 450.0:
                b = _bearing_info(snap.pos, (ux, 0.0, uz), rb.pos)
                if b["dot_fwd"] > 0.85:
                    rb_penalty += 400.0

        score = min(min_cop_d, 800.0) + min(min_rb_d, 600.0) * 0.6 + dot_fwd * 150.0 - rb_penalty
        if score > best_score:
            best_score = score
            best_target = cand
            best_bearing = _bearing_info(snap.pos, snap.fwd, cand)

    return {
        "name": "Clear Escape Vector (450m)",
        "pos": [round(best_target[0], 1), round(best_target[1], 1), round(best_target[2], 1)],
        "distance_m": 450.0,
        "clock_bearing": best_bearing["clock"],
        "direction_en": best_bearing["relative_dir_en"],
        "direction_id": best_bearing["relative_dir_id"],
        "turn_en": best_bearing.get("turn_en", "straight ahead"),
        "turn_id": best_bearing.get("turn_id", "lurus terus"),
        "source": "dynamic_vector",
    }


def analyze_vehicles_and_tires(
    snap: Optional[TelemetrySnapshot],
    target_name: str = "",
) -> Dict[str, Any]:
    if snap is None or not snap.in_game:
        return {"status": "not_in_game"}

    player_prof = _format_vehicle_profile(
        snap.player_car_model,
        snap.player_rim_name,
        snap.player_upgrades,
        snap.player_junkman_mask,
        snap.player_tire_damage,
        snap.player_blown_tires,
    )
    player_prof["speed_kmh"] = round(snap.speed_kmh, 1)
    player_prof["gear"] = snap.gear

    rivals_out: List[Dict[str, Any]] = []
    for r in sorted(snap.racers, key=lambda x: (x.rank if x.rank > 0 else 99, x.dist_3d)):
        if r.is_player:
            continue
        prof = _format_vehicle_profile(
            r.car_model, r.rim_name, r.upgrades, r.junkman_mask, r.tire_damage, r.blown_tires
        )
        prof.update({
            "rank": r.rank,
            "name": r.name,
            "distance_m": round(r.dist_3d, 1),
            "signed_ahead_m": round(r.signed_ahead_m, 1),
            "speed_kmh": round(r.speed_kmh, 1),
        })
        rivals_out.append(prof)

    matched = None
    q = (target_name or "").strip().lower()
    if q:
        if q in ("player", "saya", "aku", "gue", "me", "my car", "mobil saya", "mobilku"):
            matched = {"role": "player", **player_prof}
        elif q in ("p1", "leader", "juara 1", "posisi 1", "pertama"):
            p1_racer = next((x for x in snap.racers if x.rank == 1), None)
            if p1_racer:
                if p1_racer.is_player:
                    matched = {"role": "player_p1", **player_prof}
                else:
                    matched = next((rv for rv in rivals_out if rv["rank"] == 1), None)
        elif q in ("ahead", "front", "depan", "lawan depan"):
            ahead = [rv for rv in rivals_out if rv["signed_ahead_m"] > 0]
            if ahead:
                matched = min(ahead, key=lambda x: x["distance_m"])
        elif q in ("behind", "rear", "belakang", "lawan belakang"):
            behind = [rv for rv in rivals_out if rv["signed_ahead_m"] <= 0]
            if behind:
                matched = min(behind, key=lambda x: x["distance_m"])
        else:
            for rv in rivals_out:
                if q in rv["name"].lower() or q in rv["car_model"].lower():
                    matched = rv
                    break

    return {
        "status": "ok",
        "in_race": snap.in_race,
        "player_vehicle": player_prof,
        "rivals": rivals_out,
        "matched_vehicle": matched,
    }


def match_music_track(tracks: List[TrackSnap], query: str) -> Optional[TrackSnap]:
    q = (query or "").strip().lower()
    if not q or not tracks:
        return None
    for t in tracks:
        if q == t.title.lower() or q == t.artist.lower():
            return t
    for t in tracks:
        combined = f"{t.title} {t.artist}".lower()
        if q in combined:
            return t
    tokens = [tok for tok in q.replace("-", " ").split() if len(tok) >= 2]
    if not tokens:
        return None
    best_track = None
    best_hits = 0
    for t in tracks:
        combined = f"{t.title} {t.artist}".lower()
        hits = sum(1 for tok in tokens if tok in combined)
        if hits > best_hits:
            best_hits = hits
            best_track = t
    return best_track if best_hits > 0 else None


def resolve_hack_target(
    snap: Optional[TelemetrySnapshot],
    target_query: str = "",
) -> Dict[str, Any]:
    """Resolve an enemy racer or police car target for the 3-second ECU brake hack."""
    if snap is None or not snap.in_game:
        return {"ok": False, "error": "not_in_game"}

    raw_q = (target_query or "").strip().lower()
    # Strip polite filler words if the model passes phrase fragments
    for noise in ("kendaraan", "mobil", "vehicle", "car", "dan matikan mesinnya", "matikan mesin", "musuh"):
        raw_q = raw_q.replace(noise, " ")
    q = " ".join(raw_q.split())

    rivals = [r for r in snap.racers if not r.is_player]
    ground_cops = [c for c in snap.cops if not c.is_heli]

    def _cop_result() -> Dict[str, Any]:
        if not ground_cops:
            return {"ok": False, "error": "Tidak ada mobil polisi aktif di sekitar sekarang."}
        nearest_cop = min(ground_cops, key=lambda c: c.dist_m)
        cop_label = "POLICE" if snap.language_id == 0 else "POLISI"
        return {
            "ok": True,
            "target_kind": -2,
            "target_name": cop_label,
            "rank": 0,
            "car_model": "Police Interceptor",
            "dist_m": round(nearest_cop.dist_m, 1),
            "is_cop": True,
        }

    def _racer_result(r: Any, kind: int) -> Dict[str, Any]:
        return {
            "ok": True,
            "target_kind": kind,
            "target_name": r.name,
            "rank": r.rank,
            "car_model": format_car_model(r.car_model),
            "dist_m": round(r.dist_3d, 1),
            "is_cop": False,
        }

    # 1. Explicit police target
    if any(k in q for k in ("polisi", "cop", "police", "patroli")):
        return _cop_result()

    # 2. Explicit rank target (P1..P8, posisi 1..8, leader, pertama)
    rank_req: Optional[int] = None
    if any(k in q for k in ("p1", "posisi 1", "juara 1", "leader", "pertama", "terdepan", "first")):
        rank_req = 1
    else:
        for d in range(2, 9):
            if f"p{d}" in q or f"posisi {d}" in q or f"juara {d}" in q or f"#{d}" in q:
                rank_req = d
                break

    if rank_req is not None:
        player_at_rank = next((r for r in snap.racers if r.is_player and r.rank == rank_req), None)
        if player_at_rank is not None:
            return {"ok": False, "error": f"Kamu sendiri sedang berada di posisi P{rank_req}!"}
        rival_at_rank = next((r for r in rivals if r.rank == rank_req), None)
        if rival_at_rank is not None:
            return _racer_result(rival_at_rank, rank_req)
        return {"ok": False, "error": f"Pembalap lawan di posisi P{rank_req} tidak ditemukan."}

    # 3. Directional target (depan/ahead, belakang/behind)
    if any(k in q for k in ("depan", "ahead", "front")):
        ahead = [r for r in rivals if r.signed_ahead_m > 0]
        if ahead:
            return _racer_result(min(ahead, key=lambda r: r.dist_3d), 0)
        if ground_cops:
            return _cop_result()
        return {"ok": False, "error": "Tidak ada kendaraan lawan di depan kamu."}

    if any(k in q for k in ("belakang", "behind", "rear")):
        behind = [r for r in rivals if r.signed_ahead_m <= 0]
        if behind:
            return _racer_result(min(behind, key=lambda r: r.dist_3d), 0)
        if ground_cops:
            return _cop_result()
        return {"ok": False, "error": "Tidak ada kendaraan lawan di belakang kamu."}

    # 4. Name or car model match (when q is specific and not generic nearest/enemy)
    generic_words = {"", "lawan", "terdekat", "nearest", "enemy", "rival", "closest"}
    if q and q not in generic_words:
        for r in rivals:
            if q in r.name.lower() or q in r.car_model.lower() or q in format_car_model(r.car_model).lower():
                return _racer_result(r, 0)
        # Try token-by-token match (e.g. "si razor")
        for tok in q.split():
            if len(tok) < 2 or tok in generic_words or tok in ("si", "yang", "the"):
                continue
            for r in rivals:
                if tok in r.name.lower() or tok in r.car_model.lower():
                    return _racer_result(r, 0)
        return {"ok": False, "error": f"Target kendaraan '{target_query}' tidak ditemukan di radar."}

    # 5. Generic / empty query -> closest enemy ahead, else closest rival, else nearest cop
    if rivals:
        ahead = [r for r in rivals if r.signed_ahead_m > 0]
        best = min(ahead, key=lambda r: r.dist_3d) if ahead else min(rivals, key=lambda r: r.dist_3d)
        return _racer_result(best, -1)
    if ground_cops:
        return _cop_result()
    return {"ok": False, "error": "Tidak ada kendaraan musuh atau polisi di radar untuk di-hack."}


class ProactiveAlertMonitor:
    """Hands-free edge-triggered tactical radio alert monitor (no PTT required)."""

    def __init__(self, global_cooldown_sec: float = 8.0):
        self.global_cooldown_sec = float(global_cooldown_sec)
        self.reset()

    def reset(self):
        self._initialized = False
        self._last_global_alert_at = 0.0
        self._event_cooldowns: Dict[str, float] = {}
        self._prev_blown_tires = 0
        self._prev_damaged_wheels = 0
        self._prev_heli_present = False
        self._prev_in_race = False
        self._prev_player_rank = 0

    def _can_fire(self, event_name: str, now: float, event_cd: float, min_global_cd: Optional[float] = None) -> bool:
        g_cd = self.global_cooldown_sec if min_global_cd is None else float(min_global_cd)
        if self._last_global_alert_at > 0.0 and (now - self._last_global_alert_at) < g_cd:
            return False
        last_ev = self._event_cooldowns.get(event_name, 0.0)
        if last_ev > 0.0 and (now - last_ev) < event_cd:
            return False
        return True

    def _record_fire(self, event_name: str, now: float):
        self._last_global_alert_at = now
        self._event_cooldowns[event_name] = now

    def check(self, snap: Optional[TelemetrySnapshot], now: float, language_id: int) -> Optional[Dict[str, Any]]:
        if snap is None or not snap.in_game:
            self.reset()
            return None
        if snap.is_paused:
            return None

        damaged_wheels = sum(1 for d in (snap.player_tire_damage or ()) if int(d) > 0)
        blown = int(snap.player_blown_tires)
        heli = bool(snap.in_pursuit and snap.heli_present)
        in_race = bool(snap.in_race)
        player_rank = int(snap.player_rank)

        if not self._initialized:
            self._initialized = True
            self._prev_blown_tires = blown
            self._prev_damaged_wheels = damaged_wheels
            self._prev_heli_present = heli
            self._prev_in_race = in_race
            self._prev_player_rank = player_rank
            return None

        is_en = (language_id == 0)
        selected: Optional[Dict[str, Any]] = None

        # Priority 1: Blown or punctured player tire
        if (blown > self._prev_blown_tires or damaged_wheels > self._prev_damaged_wheels) and self._can_fire(
            "tire_damaged", now, event_cd=6.0, min_global_cd=3.0
        ):
            bad_wheels = [
                _WHEEL_LABELS[i]
                for i, dmg in enumerate(snap.player_tire_damage or ())
                if i < len(_WHEEL_LABELS) and int(dmg) > 0
            ]
            wheel_str = ", ".join(bad_wheels) if bad_wheels else ("tire" if is_en else "ban")
            self._record_fire("tire_damaged", now)
            if is_en:
                selected = {
                    "event": "tire_damaged",
                    "hud_banner": f"ALERT: TIRE BLOWN ({wheel_str.upper()})",
                    "prompt": f"[PROACTIVE ALERT] Driver's tire just punctured/blew out ({wheel_str}, total {blown} blown). Deliver an immediate 1-sentence cockpit warning advising how to recover.",
                }
            else:
                selected = {
                    "event": "tire_damaged",
                    "hud_banner": f"PERINGATAN: BAN PECAH ({wheel_str.upper()})",
                    "prompt": f"[ALERT PROAKTIF] Ban pemain baru saja bocor/pecah ({wheel_str}, total {blown} pecah). Berikan peringatan radio kokpit super singkat (1 kalimat tegas) tentang kondisi ban & pengendalian!",
                }

        # Priority 2: Roadblock < 200m ahead
        if selected is None and snap.roadblocks:
            rbs_ahead = []
            for rb in snap.roadblocks:
                if rb.dist_m < 200.0:
                    b = _bearing_info(snap.pos, snap.fwd, rb.pos)
                    if b["dot_fwd"] > 0.35:
                        rbs_ahead.append((rb.dist_m, b))
            if rbs_ahead and self._can_fire("roadblock_ahead", now, event_cd=14.0):
                dist_m, bearing = min(rbs_ahead, key=lambda x: x[0])
                d_int = int(round(dist_m))
                self._record_fire("roadblock_ahead", now)
                if is_en:
                    selected = {
                        "event": "roadblock_ahead",
                        "dist_m": round(dist_m, 1),
                        "hud_banner": f"ALERT: ROADBLOCK {d_int}M AHEAD!",
                        "prompt": f"[PROACTIVE ALERT] Police roadblock detected {d_int} meters {bearing['relative_dir_en']} ahead! Give a sharp 1-sentence warning to dodge the rear/edges.",
                    }
                else:
                    selected = {
                        "event": "roadblock_ahead",
                        "dist_m": round(dist_m, 1),
                        "hud_banner": f"AWAS: ROADBLOCK {d_int}M DI DEPAN!",
                        "prompt": f"[ALERT PROAKTIF] Roadblock polisi terdeteksi {d_int} meter {bearing['relative_dir_id']} di depan! Berikan peringatan kilat 1 kalimat agar menghantam bagian ekor/sisi mobil polisi.",
                    }

        # Priority 3: Police helicopter arrived during pursuit
        if selected is None and heli and not self._prev_heli_present and self._can_fire(
            "heli_arrived", now, event_cd=30.0
        ):
            self._record_fire("heli_arrived", now)
            heat_int = int(max(1, round(snap.heat_level)))
            if is_en:
                selected = {
                    "event": "heli_arrived",
                    "heat": snap.heat_level,
                    "hud_banner": "ALERT: POLICE CHOPPER OVERHEAD!",
                    "prompt": f"[PROACTIVE ALERT] Police helicopter just arrived overhead at Heat {heat_int}! Warn the driver in 1 crisp sentence to dive under tunnels or bridges.",
                }
            else:
                selected = {
                    "event": "heli_arrived",
                    "heat": snap.heat_level,
                    "hud_banner": "AWAS: HELIKOPTER POLISI TIBA!",
                    "prompt": f"[ALERT PROAKTIF] Helikopter polisi baru saja tiba di atas (Heat {heat_int})! Berikan peringatan kilat 1 kalimat agar cari terowongan atau bawah jembatan.",
                }

        # Priority 4: Rival overtook player in P1 or P2
        if (
            selected is None
            and in_race
            and self._prev_in_race
            and self._prev_player_rank in (1, 2)
            and player_rank > self._prev_player_rank
            and self._can_fire("rival_overtake_p1_p2", now, event_cd=12.0)
        ):
            lost_pos = self._prev_player_rank
            rivals = [r for r in snap.racers if not r.is_player]
            overtaker = next((r for r in rivals if r.rank == lost_pos), None)
            if overtaker is None and rivals:
                ahead = [r for r in rivals if r.signed_ahead_m > 0]
                overtaker = min(ahead, key=lambda r: r.dist_3d) if ahead else min(rivals, key=lambda r: r.dist_3d)
            r_name = overtaker.name if overtaker else "Rival"
            r_car = format_car_model(overtaker.car_model) if overtaker else ""
            gap_m = int(round(abs(overtaker.dist_3d))) if overtaker else 0
            self._record_fire("rival_overtake_p1_p2", now)
            if is_en:
                selected = {
                    "event": "rival_overtake_p1_p2",
                    "lost_pos": lost_pos,
                    "new_rank": player_rank,
                    "rival_name": r_name,
                    "hud_banner": f"OVERTAKEN BY {r_name.upper()} (P{lost_pos})!",
                    "prompt": f"[PROACTIVE ALERT] Rival {r_name} ({r_car}) just overtook the driver to take P{lost_pos} ({gap_m}m ahead, driver now P{player_rank}). Call it out in 1 sharp sentence!",
                }
            else:
                selected = {
                    "event": "rival_overtake_p1_p2",
                    "lost_pos": lost_pos,
                    "new_rank": player_rank,
                    "rival_name": r_name,
                    "hud_banner": f"DISALIP {r_name.upper()} DI P{lost_pos}!",
                    "prompt": f"[ALERT PROAKTIF] Lawan {r_name} ({r_car}) baru saja menyalip dan merebut P{lost_pos} ({gap_m}m di depan, pemain sekarang P{player_rank}). Kabari pemain dalam 1 kalimat singkat tegas!",
                }

        # Always advance edge-detection baseline
        self._prev_blown_tires = blown
        self._prev_damaged_wheels = damaged_wheels
        self._prev_heli_present = heli
        self._prev_in_race = in_race
        self._prev_player_rank = player_rank
        return selected
