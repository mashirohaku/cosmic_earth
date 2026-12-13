# M5Stack StopWatch 開発環境

M5Stack StopWatch 向けに、複数のアプリを一つのファームウェアに組み込み、端末のランチャーから切り替えるプロジェクトです。[Cosmic Earth](docs/cosmic_earth.md) は地球を表示し、IceCube の GCN 速報で流れ星を表示します。

## 基盤

- 公式 [M5StopWatch-UserDemo](https://github.com/m5stack/M5StopWatch-UserDemo) のコミット `1eac41431de49ca72fc288d16c4fdd44adf67339` を Git サブモジュールとして固定。
- ESP-IDF v5.5.5、ESP32-S3、C++。公式の依存関係定義とパッチを使用。
- 公式ランチャー、Mooncake、表示・タッチなどの共通機能を活用。
- `.tools/` はローカル専用。ビルド成果物や秘密情報は Git 管理しない。

## 初期設定とビルド

macOS、Git、Python 3.11、CMake と Xcode Command Line Tools が必要です。初期設定にはネットワーク接続と十分な空き容量が必要です。USB 接続は不要です。

```sh
cd cosmic_earth
./scripts/setup.sh
./scripts/build.sh
```

初期設定は ESP-IDF と必要ツールを `.tools/` にダウンロードし、公式の `fetch_repos.py` でライブラリを取得します。公式依存の一部はタグ指定のため、タグが外部で変更された場合の完全な再現性は保証されません。取得後のコミットは `docs/dependencies.txt` に記録しています。バージョンの記録は `config/project.toml` にも記載していますが、セットアップスクリプトが参照する設定ファイルではありません。

SDL2 がインストール済みの場合、USB 接続せずデスクトップ用シミュレーターもビルドできます。

```sh
cd cosmic_earth
./scripts/build-simulator.sh
./firmware/simu/build/m5gfx_cpp_simulator
```

シミュレーターは実機のハードウェアや動作を完全には再現しません。

macOS arm64 環境で公式デモの実機向けビルドとシミュレーターのビルドを確認しています。公式コードにはビルド時の警告があります。

## 実機接続時

書き込み前に対象端末のバックアップを取り、保管してください。バックアップには端末固有の設定や機密情報が含まれることがあるため、Gitに追加しないでください。別の端末への復元には使わないでください。

書き込みは既存ファームウェアや設定を上書きする可能性があります。再実行前にバックアップと復旧方法を確認してください。公式の[ダウンロードモード手順](https://docs.m5stack.com/en/arduino/stopwatch/program)と[工場出荷時ファームウェアの復旧手順](https://docs.m5stack.com/en/guide/restore_factory/stopwatch)も参照してください。

## アプリの追加

公式コードは `firmware/` に固定し、独自コードは `apps/` にまとめます。現時点で Cosmic Earth は `patches/01_cosmic_earth.patch` を通じて公式ファームウェアに組み込みます。他のアプリは追加の登録作業が必要です。画面や Wi-Fi は共通サービスを使用し、アプリ追加時には全体を再ビルドします。

## 機密情報

認証情報は `.env` 等の Git 管理対象外ファイルに置きます。設定をファームウェアに組み込む場合、バイナリにも含まれ得る点に注意してください。

## ライセンス

このリポジトリの独自ソースコードとドキュメントは MIT License で公開します。著作権表示とライセンス文を保持すれば、商用利用や改変を含めて再利用できます。リポジトリ全体に一律で適用されるものではありません。公式ファームウェアの `firmware/` は独自の MIT License、地球画像は EOxCloudless の CC BY-NC-SA 4.0（非商用・継承条件あり）です。各素材・依存ライブラリの表示と条件はそれぞれのライセンスに従ってください。詳細は [LICENSE](LICENSE) と [Cosmic Earth の出典](docs/cosmic_earth.md) を参照してください。
