# Room Space Lab（JUCE プラグイン）

by Johan Plus Kei — 部屋の寸法・6面の材質・家具の配置や散らかり具合・音源とステレオマイクの向きから、初期反射・低域室内モード・後期残響を「動かして・見て・聴いて」再現できる VST・AU 対応空間音響プラグイン（VST3 / AU / Standalone）。

![Room Space Lab](docs/screenshot-main.png)

🔗 **学習ラボ・関連ページ / Learning labs & links：** [Learning labs（GitHub Pages）](https://kazufumi01.github.io/) ・ [Room / Space（Web ブラウザ版）](https://kazufumi01.github.io/room-space/) ・ [目次・解説記事（Seesaa・日本語）](https://jpk.seesaa.net/article/521891797.html)

## ⬇️ ダウンロード / Download

**[最新版をダウンロード / Download latest](https://github.com/kazufumi01/RoomSpaceLab/releases/latest)** — 無料配布中 / Free

| | 手動インストール（おすすめ） | インストーラー |
|---|---|---|
| **Mac**（macOS 11+, Apple Silicon / Intel） | [`RoomSpaceLab-0.1.6-mac.zip`](https://github.com/kazufumi01/RoomSpaceLab/releases/latest/download/RoomSpaceLab-0.1.6-mac.zip) | [`RoomSpaceLab-0.1.6-mac.pkg`](https://github.com/kazufumi01/RoomSpaceLab/releases/latest/download/RoomSpaceLab-0.1.6-mac.pkg) |
| **Windows**（10 / 11, 64bit）⚠️未検証 | [`RoomSpaceLab-0.1.6-win64.zip`](https://github.com/kazufumi01/RoomSpaceLab/releases/latest/download/RoomSpaceLab-0.1.6-win64.zip) | [`RoomSpaceLab-0.1.6-win64.exe`](https://github.com/kazufumi01/RoomSpaceLab/releases/latest/download/RoomSpaceLab-0.1.6-win64.exe) |

- インストール方法：**[INSTALL.md](INSTALL.md)**（日本語 / English）
- ⚠️ **Windows 版は実機での動作確認ができていません**（自動ビルドで作成。VST3 と Standalone）。 / The Windows build is untested on real hardware.
- Apple の公証・Windows のコード署名をしていないため、初回のみ警告が出ます。
- 不具合・要望は [Issues](https://github.com/kazufumi01/RoomSpaceLab/issues) へ。

---

## 主な機能

- **部屋形状・材質・生活空間プリセット**
  - 長方形 / L 字型の平面形状、幅・奥行・高さ（最大 30 × 40 × 12 m）
  - 床・天井・東西南北壁の 6 面それぞれに 8 種類の材質（コンクリート／しっくい／木材／ガラス／カーテン／カーペット／吸音材／客席）を設定可能
  - 5 つの生活空間プリセット（リビング／寝室／キッチン／浴室／和室）を収録
- **平面図での直感操作（Plan View）**
  - 音源（S）・ステレオマイク（M）をドラッグで移動、指向性矢印先端をドラッグして向きと指向幅（20°〜360°）を調整
  - 16 種類の家具・音響オブジェクト（ソファ・ベッド・本棚・吸音ボード・乱反射板・開放窓・ガラス窓など）を追加し、平面図上で移動・回転（箱形状の経路遮蔽に反映）
- **散らかり・粗密分布（Clutter & Density）**
  - `Clutter`（0–100%）と `Seed` で小物・凹凸による反射散乱（フラッターエコー抑制）と多孔質吸音を一括調整
  - `Bias X` / `Bias Y` / `Wall-Center` で部屋内の物の粗密ムラを制御し、平面図上の散布ドットで可視化
- **物理モデルに基づく DSP エンジン**
  - **3 帯域初期反射（最大 4 次像音源法）**：壁材・家具遮蔽・空気吸収を Low / Mid / High で独立計算し、操作時は 15 ms のクリックレス・クロスフェードで滑らかに追従
  - **低域室内モード共振**：`modeLimitHz` 以下の顕著な上位 16 モードを並列共振器として音に付加
  - **16 ライン Hadamard FDN 後期残響**：2 段 Allpass 拡散器＋密な平坦 Build-up FIR＋微小モジュレーション＋Eyring 5 帯域減衰、マイク間隔連動のステレオ相関（IACC）制御
  - **残響タイム表示と手動指定**：部屋計算の RT60 と実効 RT60 を常時表示し、`Manual decay time` で周波数バランスを保ったまま全体の減衰時間（0.15–8.00 s）を指定可能
- **解析・書き出し・UI**
  - インパルス応答（ETC 0–500 ms）・室内モード・帯域別残響時間（T60）の 3 グラフをリアルタイム表示
  - 24-bit ステレオ RIR WAV 書き出し、操作中パラメーターの音変化解説、日本語 / English 切替

---

## ビルド

```bash
./build.sh            # 手元の JUCE（~/Documents/jpkplugins/JUCE）を使う。無ければ CMake が JUCE 9.0.4 を取得
```

- Windows は GitHub Actions（`.github/workflows/build.yml`）で VST3 / Standalone をビルドし、Inno Setup でインストーラーを作成
- Mac のインストーラー作成：`packaging/mac/build_pkg.sh [version]` ／ `packaging/mac/build_zip.sh [version]`（出力は `dist/`）

## ライセンス

JUCE は **Starter ライセンス** で使用。配布物はフリーウェア使用許諾（`packaging/mac/resources/license.txt`）に従います。
ソースは学習目的で公開していますが、無断での再配布・販売はできません。

---

**Johan Plus Kei** — [Spotify](https://open.spotify.com/artist/30PV2gqUbDDwvuWtKaok0x) ・ [Apple Music](https://music.apple.com/us/artist/johan-plus-kei/519360150) ・ [X](https://x.com/johanpluskei) ・ [Instagram](https://www.instagram.com/johanpluskei) ・ [Learning labs](https://kazufumi01.github.io/)

## Support / 支援

Room Space Lab is free. If it helps your mixing or your classes, you can support development with a one-time tip via [PayPal](https://paypal.me/johanpluskei). More ways to help: <https://kazufumi01.github.io/support/>

Room Space Lab は無料です。ミックスや授業で役立ったら、[PayPal](https://paypal.me/johanpluskei) からの投げ銭で開発を支えていただけるとうれしいです。
