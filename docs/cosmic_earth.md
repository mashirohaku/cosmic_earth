# Cosmic Earth

StopWatch のランチャーから Cosmic Earth を開くと地球を表示します。GCN 速報を受信すると流れ星が現れ、観測種別、イベント名、取得できる場合は赤経 RA・赤緯 DEC（度）を表示します。対象は IceCube、CHIME、DSA-110、Einstein Probe、Swift/BAT-GUANO、LVK、MAXI、Super-Kamiokande、SNEWS2 の選択済み11トピックです。位置を含まない速報は位置不明として表示します。ニュートリノは荷電宇宙線そのものではありません。座標は天球上の位置であり、方位磁針の東西南北ではありません。

LVK や SNEWS2 の確率地図（HEALPix）は解析せず、数値座標が含まれない場合は位置不明と表示します。IceCube の LVK 追観測では `most_probable_direction` の座標を使い、候補天体の確定位置とは扱いません。試験・シミュレーションの速報は実観測として転送しません。BOOM と Circulars はユーザーの選択に従い対象外です。

地球の画像には EOxCloudless の Sentinel-2 cloudless 2025 を使用し、WMS の EPSG:4326 地図画像（1024×512）をファームウェアに組み込んでいます。端末が起動時に地図を球面へ投影しているため、ネットワーク接続は不要です。B ボタンで出典画面を表示します。

EOxCloudless https://cloudless.eox.at by EOX IT Services GmbH (Contains modified Copernicus Sentinel data 2025)。地図を球面表示に変換しています。[CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/)（非商用利用）。[EOX のライセンス条件](https://cloudless.eox.at/documentation/license)を参照してください。商用利用には別途ライセンスが必要です。

元画像は次の WMS リクエストで再取得できます。

```sh
curl -fL 'https://tiles.maps.eox.at/map?SERVICE=WMS&VERSION=1.1.1&REQUEST=GetMap&LAYERS=s2cloudless-2025&STYLES=&SRS=EPSG:4326&BBOX=-180,-90,180,90&WIDTH=1024&HEIGHT=512&FORMAT=image%2Fjpeg' -o apps/cosmic_earth/assets/earth_eox_2025.jpg
```

Gold/Bronze は IceCube の速報分類です。星は速報種別の年間件数に基づく独自のレア度で、誤警報率や確定度ではありません。境界と色・本数は [レア度仕様](01_rarity_spec.md) を参照してください。IceCube の速報では宇宙起源の推定確率 `p_astro` がある場合に併記します。観測位置は誤差を含みます。現在表示中のイベントについて取り消し通知を受信した場合は取り消しと表示します。アプリを開いていない間に受信した取り消しは反映されません。

地球は自動回転し、速報の詳細は受信後15秒間、地球に重ねて表示します。受信した異なる速報を新しい順に最大10件保存します。詳細が閉じた状態で A ボタンを押すと最新の速報、表示中に押すと順番に古い速報を表示し、最古の次は最新に戻ります。画面下の `1/10` などは新しい順の位置です。保存済み事象の改訂や取り消しは同じ履歴を更新します。履歴は NVS に保存され、通常の再起動後も保持されます。アプリが閉じている間に届いた速報は保存されません。B ボタンは画像の出典表示、A と B の同時押しはホームに戻ります。

速報種別、観測方向、取り消し、誤警報率の案内は日本語で表示します。固有のイベント ID と画像出典の正式表記は原文を保持します。文字表示には M5GFX 同梱の IPA 日本語ゴシックフォントを使用します。

## 動作の仕組み

Mac の中継プログラムが認証付き GCN Kafka に継続接続し、同一 LAN に UDP で速報を送ります。StopWatch のアプリを開いている間に受信します。アプリを閉じている間の速報やネットワーク切断中の速報は保持しません。UDP は配達を保証せず、同一 LAN の他の機器もパケットを送信・傍受できます。中継は信頼できるローカルネットワークで使用してください。

## 初期設定

1. [GCN の手順](https://gcn.nasa.gov/docs/client)に従ってアカウントと Notice 用 Client ID / Client Secret を用意します。トピックは `config/cosmic_earth.toml` に記載しています。
2. リポジトリ直下の `.env.example` を参考に、同ディレクトリの `.env` に `GCN_CLIENT_ID` と `GCN_CLIENT_SECRET` を設定します。値は他人に見せず、Git に入れないでください。
3. StopWatch の Settings > Wi-Fi から Mac と同じ Wi-Fi に接続します。Wi-Fi の設定方法は公式の設定画面に従ってください。
4. Mac で次を実行し、動作中は維持します。

```sh
cd cosmic_earth
./scripts/setup-gcn.sh
./.tools/gcn-venv/bin/python bridge/gcn_bridge.py
```

5. ランチャーで Cosmic Earth を開きます。A と B の同時押しでホームに戻ります。速報は頻繁には来ません。

中継プログラムは接続確認用の `gcn.heartbeat` も受信し、最初の受信時に「GCN接続確認」と表示します。heartbeat は天文速報として転送しません。

## デモ

実速報を待たずに動きを確認するには、アプリを開いた状態で次を実行します。`DEMO-NOT-REAL` と表示される架空データです。

```sh
cd cosmic_earth
./.tools/gcn-venv/bin/python bridge/gcn_bridge.py --demo
```

初期送信先は全体ブロードキャスト `255.255.255.255` です。届かない場合は `config/cosmic_earth.toml` の `udp_host` をお使いのネットワークのブロードキャストアドレス（例: `192.168.x.255`）、または StopWatch の IP アドレスに変更してください。Wi-Fi の端末間通信が禁止されている場合、またはブロードキャストが別サブネットへ届かない場合は受信できません。

## ビルド

`scripts/build.sh` は公式ファームウェアに `patches/01_cosmic_earth.patch` を適用し、`apps/cosmic_earth` をビルドします。公式サブモジュールにはこの差分が残ります。別環境では `scripts/setup.sh` の後に `scripts/build.sh` を実行してください。現在の公式デスクトップシミュレーターにはこのアプリは組み込まれません。
