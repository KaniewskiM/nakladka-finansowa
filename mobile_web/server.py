import json
import mimetypes
import os
import random
import socket
import time
import urllib.parse
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_DIR = os.path.dirname(BASE_DIR)


USER_AGENT = (
    "Mozilla/5.0 (Windows NT 10.0; Win64; x64) "
    "AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36"
)

_price_cache = {"ts": 0.0, "data": None}


def fetch_json(url, timeout=8):
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        return json.loads(resp.read().decode("utf-8"))


def fetch_yahoo_quote(ticker):
    url = f"https://query1.finance.yahoo.com/v8/finance/chart/{urllib.parse.quote(ticker)}?interval=1d&range=1d"
    data = fetch_json(url)
    res = data.get("chart", {}).get("result", [])
    if not res:
        return None
    meta = res[0].get("meta", {})
    price = float(meta.get("regularMarketPrice") or 0.0)
    prev = float(meta.get("chartPreviousClose") or meta.get("previousClose") or 0.0)
    change = ((price - prev) / prev * 100.0) if prev > 0 else 0.0
    return (price, change) if price > 0 else None


def get_all_prices():
    now = time.time()
    if _price_cache["data"] is not None and (now - _price_cache["ts"]) < 20:
        return _price_cache["data"]

    tickers = ["BTC-USD", "ETH-USD", "USDPLN=X", "EURPLN=X", "BZ=F", "^IXIC", "^GSPC"]
    quotes = {}
    for t in tickers:
        try:
            q = fetch_yahoo_quote(t)
            if q:
                quotes[t] = q
        except Exception:
            pass

    usd_pln = quotes.get("USDPLN=X", (0.0, 0.0))[0]
    btc_usd, btc_chg = quotes.get("BTC-USD", (0.0, 0.0))
    eth_usd, eth_chg = quotes.get("ETH-USD", (0.0, 0.0))

    gold_price, gold_chg = 0.0, 0.0
    try:
        nbp = fetch_json("https://api.nbp.pl/api/cenyzlota/last/2?format=json")
        if len(nbp) >= 2:
            prev_g = float(nbp[0]["cena"])
            gold_price = float(nbp[1]["cena"])
            if prev_g > 0:
                gold_chg = (gold_price - prev_g) / prev_g * 100.0
        elif len(nbp) == 1:
            gold_price = float(nbp[0]["cena"])
    except Exception:
        pass

    assets = []

    def add_asset(name, ticker, price, chg, unit, decimals=2, is_nbp_gold=False):
        assets.append({
            "name": name,
            "ticker": ticker,
            "isNbpGold": is_nbp_gold,
            "price": price,
            "formattedPrice": f"{price:.{decimals}f} {unit}" if price > 0 else "Błąd",
            "changePercent": chg,
            "formattedChange": f"{'+' if chg >= 0 else ''}{chg:.2f}%" if price > 0 else "",
        })

    add_asset("BTC/PLN", "BTC-PLN", btc_usd * usd_pln if (btc_usd > 0 and usd_pln > 0) else 0.0, btc_chg, "zł", 2)
    add_asset("BTC/USD", "BTC-USD", btc_usd, btc_chg, "$", 2)
    add_asset("USD/PLN", "USDPLN=X", usd_pln, quotes.get("USDPLN=X", (0.0, 0.0))[1], "zł", 4)
    eur_pln, eur_chg = quotes.get("EURPLN=X", (0.0, 0.0))
    add_asset("EUR/PLN", "EURPLN=X", eur_pln, eur_chg, "zł", 4)
    brent, brent_chg = quotes.get("BZ=F", (0.0, 0.0))
    add_asset("Ropa Brent/USD", "BZ=F", brent, brent_chg, "$", 2)
    add_asset("Złoto 1g/PLN", "", gold_price, gold_chg, "zł", 2, is_nbp_gold=True)
    add_asset("ETH/PLN", "ETH-PLN", eth_usd * usd_pln if (eth_usd > 0 and usd_pln > 0) else 0.0, eth_chg, "zł", 2)
    nasdaq, nasdaq_chg = quotes.get("^IXIC", (0.0, 0.0))
    add_asset("NASDAQ/USD", "^IXIC", nasdaq, nasdaq_chg, "pkt", 2)
    sp500, sp500_chg = quotes.get("^GSPC", (0.0, 0.0))
    add_asset("SP500/USD", "^GSPC", sp500, sp500_chg, "pkt", 2)

    payload = {
        "updatedAt": time.strftime("%H:%M:%S"),
        "assets": assets,
    }
    _price_cache["ts"] = now
    _price_cache["data"] = payload
    return payload


def get_chart_data(ticker, rng, is_nbp_gold):
    interval_map = {"24h": "5m", "7d": "1h", "10y": "1mo"}
    interval = interval_map.get(rng, "1d")

    if is_nbp_gold and rng != "10y":
        days_map = {"24h": 2, "7d": 7, "30d": 30, "3mo": 90, "6mo": 180, "1y": 365}
        days = days_map.get(rng, 30)
        arr = fetch_json(f"https://api.nbp.pl/api/cenyzlota/last/{days}?format=json")
        points = [{"t": item["data"], "p": float(item["cena"])} for item in arr if float(item["cena"]) > 0]
        return {"points": points}

    converted_pln = False
    gold_fallback = False
    if is_nbp_gold and rng == "10y":
        ticker = "GC=F"
        gold_fallback = True
    elif ticker == "BTC-PLN":
        ticker = "BTC-USD"
        converted_pln = True
    elif ticker == "ETH-PLN":
        ticker = "ETH-USD"
        converted_pln = True

    usd_pln = 4.02
    if converted_pln or gold_fallback:
        q = fetch_yahoo_quote("USDPLN=X")
        if q and q[0] > 0:
            usd_pln = q[0]

    url = (
        f"https://query1.finance.yahoo.com/v8/finance/chart/{urllib.parse.quote(ticker)}"
        f"?interval={interval}&range={urllib.parse.quote(rng)}"
    )
    data = fetch_json(url)
    res = data.get("chart", {}).get("result", [])
    if not res:
        return {"points": []}

    r0 = res[0]
    closes = r0.get("indicators", {}).get("quote", [{}])[0].get("close", [])
    timestamps = r0.get("timestamp", [])

    points = []
    for ts, val in zip(timestamps, closes):
        if val is None or val <= 0:
            continue
        price = float(val)
        if gold_fallback:
            price = (price * usd_pln) / 31.1035
        elif converted_pln:
            price = price * usd_pln
        fmt = "%d.%m %H:%M" if rng in ("24h", "7d") else "%d.%m.%Y"
        points.append({"t": time.strftime(fmt, time.localtime(ts)), "p": round(price, 4)})

    return {"points": points}


class MobileHandler(BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        pass

    def send_json(self, obj, status=200):
        raw = json.dumps(obj, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(raw)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(raw)

    def send_file(self, path, content_type):
        with open(path, "rb") as fp:
            raw = fp.read()
        self.send_response(200)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def do_GET(self):
        parsed = urllib.parse.urlparse(self.path)
        path = parsed.path

        if path == "/" or path == "/index.html":
            self.send_file(os.path.join(BASE_DIR, "index.html"), "text/html; charset=utf-8")
        elif path == "/manifest.json":
            self.send_file(os.path.join(BASE_DIR, "manifest.json"), "application/manifest+json; charset=utf-8")
        elif path == "/api/prices":
            qs = urllib.parse.parse_qs(parsed.query)
            if qs.get("force") == ["1"]:
                _price_cache["ts"] = 0.0
            self.send_json(get_all_prices())
        elif path == "/api/chart":
            qs = urllib.parse.parse_qs(parsed.query)
            ticker = qs.get("ticker", [""])[0]
            rng = qs.get("range", ["30d"])[0]
            is_gold = qs.get("isNbpGold", ["0"])[0] == "1"
            try:
                self.send_json(get_chart_data(ticker, rng, is_gold))
            except Exception as exc:
                self.send_json({"points": [], "error": str(exc)}, status=500)
        else:
            self.send_error(404)


def get_local_ip():
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(("8.8.8.8", 80))
        ip = s.getsockname()[0]
        s.close()
        return ip
    except Exception:
        return "127.0.0.1"


if __name__ == "__main__":
    port = 8080
    local_ip = get_local_ip()
    print("=" * 56)
    print(" Nakładka Finansowa - Serwer dla iPhone 15 Pro")
    print("=" * 56)
    print(f" Na komputerze:       http://localhost:{port}")
    print(f" Na iPhone (Wi-Fi):   http://{local_ip}:{port}")
    print("=" * 56)
    print(" Zostaw to okno otwarte. Ctrl+C aby zatrzymac.")
    server = ThreadingHTTPServer(("0.0.0.0", port), MobileHandler)
    server.serve_forever()
