"""One-time Yangpu-scale OpenStreetMap export for the offline Qt base map."""
from __future__ import annotations

import io
import json
import math
import pathlib
import urllib.parse
import urllib.request
from collections import defaultdict

from PIL import Image, ImageDraw, ImageEnhance, ImageFont

WIDTH, HEIGHT = 4800, 3000
SOUTH, WEST, NORTH, EAST = 31.204, 121.452, 31.286, 121.605
ROOT = pathlib.Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "assets" / "city_base_map.png"
SOURCE_NOTE = ROOT / "assets" / "map_source.txt"
OVERPASS_URL = "https://overpass-api.de/api/interpreter"

QUERY = f"""
[out:json][timeout:180];
(
  way["highway"~"^(motorway|trunk|primary|secondary|tertiary|unclassified|residential)$"]({SOUTH},{WEST},{NORTH},{EAST});
  way["waterway"~"^(river|canal)$"]({SOUTH},{WEST},{NORTH},{EAST});
  way["natural"="water"]({SOUTH},{WEST},{NORTH},{EAST});
  relation["natural"="water"]({SOUTH},{WEST},{NORTH},{EAST});
  way["leisure"="park"]({SOUTH},{WEST},{NORTH},{EAST});
  way["landuse"~"^(grass|recreation_ground|village_green)$"]({SOUTH},{WEST},{NORTH},{EAST});
  node["place"~"^(suburb|neighbourhood)$"]["name"]({SOUTH},{WEST},{NORTH},{EAST});
);
out geom;
""".strip()

ROAD_STYLE = {
    "motorway": (34, 24, "#aebdcb", "#d6e0e7"),
    "trunk": (32, 22, "#b9c4ce", "#e1e7eb"),
    "primary": (28, 18, "#c5cfd7", "#edf1f3"),
    "secondary": (21, 13, "#d1d9df", "#f5f7f8"),
    "tertiary": (16, 10, "#d9e0e5", "#fafbfc"),
    "unclassified": (11, 7, "#e0e5e8", "#fbfcfc"),
    "residential": (8, 5, "#e5e9eb", "#fcfcfc"),
}


def project(lon: float, lat: float) -> tuple[float, float]:
    return ((lon - WEST) / (EAST - WEST) * WIDTH,
            (NORTH - lat) / (NORTH - SOUTH) * HEIGHT)


def points(geometry: list[dict]) -> list[tuple[float, float]]:
    return [project(item["lon"], item["lat"]) for item in geometry]


def font(size: int):
    for candidate in ("C:/Windows/Fonts/msyh.ttc", "C:/Windows/Fonts/simhei.ttf"):
        if pathlib.Path(candidate).exists():
            return ImageFont.truetype(candidate, size)
    return ImageFont.load_default()


def fetch() -> dict:
    body = urllib.parse.urlencode({"data": QUERY}).encode("utf-8")
    request = urllib.request.Request(
        OVERPASS_URL,
        data=body,
        headers={
            "User-Agent": "TransitNavigationCourseMap/1.0 (offline course map export)",
            "Content-Type": "application/x-www-form-urlencoded; charset=UTF-8",
        },
        method="POST",
    )
    with urllib.request.urlopen(request, timeout=240) as response:
        return json.load(io.TextIOWrapper(response, encoding="utf-8"))


def polygon(draw, geometry, color: str) -> None:
    pts = points(geometry)
    if len(pts) >= 3:
        draw.polygon(pts, fill=color)


def render(data: dict) -> Image.Image:
    image = Image.new("RGB", (WIDTH, HEIGHT), "#f7f6f3")
    draw = ImageDraw.Draw(image)
    buckets = defaultdict(list)
    for element in data.get("elements", []):
        tags = element.get("tags", {})
        if "highway" in tags:
            buckets["road"].append(element)
        elif tags.get("natural") == "water" or tags.get("waterway") in {"river", "canal"}:
            buckets["water"].append(element)
        elif tags.get("leisure") == "park" or tags.get("landuse") in {"grass", "recreation_ground", "village_green"}:
            buckets["park"].append(element)
        elif element.get("type") == "node" and tags.get("name"):
            buckets["place"].append(element)

    for element in buckets["water"]:
        if element.get("geometry"):
            geometry = element["geometry"]
            pts = points(geometry)
            if len(pts) >= 3 and math.dist(pts[0], pts[-1]) < 40:
                draw.polygon(pts, fill="#b9ddec")
            elif len(pts) >= 2:
                draw.line(pts, fill="#a9d7e9", width=32, joint="curve")
        for member in element.get("members", []):
            if member.get("role") in {"", "outer"} and member.get("geometry"):
                polygon(draw, member["geometry"], "#b9ddec")

    for element in buckets["park"]:
        if element.get("geometry"):
            polygon(draw, element["geometry"], "#dbeed8")

    for category in ("residential", "unclassified", "tertiary", "secondary", "primary", "trunk", "motorway"):
        for element in buckets["road"]:
            if element.get("tags", {}).get("highway") != category or not element.get("geometry"):
                continue
            geometry = points(element["geometry"])
            if len(geometry) < 2:
                continue
            outer, inner, outer_color, inner_color = ROAD_STYLE[category]
            draw.line(geometry, fill=outer_color, width=outer, joint="curve")
            draw.line(geometry, fill=inner_color, width=inner, joint="curve")

    image = ImageEnhance.Color(image).enhance(0.65)
    image = ImageEnhance.Contrast(image).enhance(0.85)
    image = Image.blend(image, Image.new("RGB", image.size, "#ffffff"), 0.10)
    draw = ImageDraw.Draw(image)
    area_font, road_font, small_font = font(34), font(30), font(20)

    place_names = set()
    for element in buckets["place"]:
        name = element.get("tags", {}).get("name", "")
        if not name or name in place_names:
            continue
        place_names.add(name)
        if len(place_names) > 8:
            break
        x, y = project(element["lon"], element["lat"])
        if 35 < x < WIDTH - 180 and 35 < y < HEIGHT - 55:
            draw.text((x, y), name, font=area_font, fill="#6c747a", anchor="mm")

    road_names = set()
    for element in buckets["road"]:
        tags = element.get("tags", {})
        name, category = tags.get("name", ""), tags.get("highway")
        geometry = element.get("geometry", [])
        if category not in {"motorway", "trunk", "primary", "secondary"} or not name or name in road_names or len(geometry) < 2:
            continue
        road_names.add(name)
        midpoint = geometry[len(geometry) // 2]
        draw.text(project(midpoint["lon"], midpoint["lat"]), name, font=road_font, fill="#68737c", anchor="mm")
        if len(road_names) >= 12:
            break

    attribution = "© OpenStreetMap contributors | ODbL 1.0"
    left, top, right, bottom = draw.textbbox((0, 0), attribution, font=small_font)
    margin = 22
    draw.rounded_rectangle((WIDTH - (right - left) - margin * 2, HEIGHT - (bottom - top) - margin * 2, WIDTH, HEIGHT), radius=8, fill="#ffffff")
    draw.text((WIDTH - margin, HEIGHT - margin), attribution, font=small_font, fill="#59636b", anchor="rd")
    return image


def main() -> None:
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    render(fetch()).save(OUTPUT, "PNG", optimize=True)
    SOURCE_NOTE.write_text("\n".join([
        "地图名称：杨浦区尺度离线课程底图",
        f"覆盖范围：{SOUTH:.3f},{WEST:.3f} 至 {NORTH:.3f},{EAST:.3f}",
        "输出尺寸：4800 × 3000（16:10）",
        "数据来源：© OpenStreetMap contributors",
        "数据许可：Open Data Commons Open Database License（ODbL）1.0",
        "获取方式：一次性从 Overpass API 获取固定范围矢量数据后本地渲染。",
        "运行时：Qt 程序仅加载 :/assets/city_base_map.png，不发起网络请求。",
        "处理内容：降低饱和度和对比度；隐藏 POI；弱化小路；保留道路、水系、公园及少量名称。",
        "说明：交通线路、站点、换乘关系、时间和费用均为后续模拟数据。",
    ]), encoding="utf-8")
    print(f"Exported {OUTPUT} ({WIDTH}x{HEIGHT})")


if __name__ == "__main__":
    main()

