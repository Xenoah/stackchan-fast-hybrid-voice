# StackChan Fast Hybrid Voice

**Fastが先に相づち、Museが並行して考える。** スタックチャン（M5Stack CoreS3）向けのローカル日本語音声会話。

- 短いあいさつは軽量のQwen3で即答。複雑な話は、Fastが相づちを選ぶ間にMuseが本回答を作る。
- 事前合成した短い相づちはVOICEVOXを毎回待たない。Museの内部思考は再生・表示しない。
- 固定4秒待ちではなく、本体が発話の終わりを推定。色と表示で「聞き取り」「Fast応答」「Muse待ち」「本回答」を区別。
- 本体の録音は手動開始が既定。自動開始を選んだ場合も、PC準備までマイクはOFF。画面タップ・無音90秒で停止し、同じ起動中には自動再開しない。
- 音声をディスクやクラウドに保存しない。短い会話文脈は中継のメモリ内のみ。LANのHTTPは暗号化されないので、信頼できる自宅等のLANで使用する。

## 構成

    CoreS3 マイク → LAN限定の中継 → Whisper
                                    ├─ Qwen3 Fast → 即答・相づち
                                    └─ Muse      → 本回答
    CoreS3 スピーカー ← VOICEVOX 音声 ← 中継

## ミニPC / gateway

Python 3.10以降（標準ライブラリのみ）。実行ファイルとモデルは各公式配布元から別途入手する。

| 役割 | 必須待受 | 開発環境で使った構成 |
|---|---|---|
| 音声合成 | 127.0.0.1:50021 | [VOICEVOX Engine](https://github.com/VOICEVOX/voicevox_engine) 0.26.2 CPU |
| 音声認識 | 127.0.0.1:50023 | [whisper.cpp server](https://github.com/ggml-org/whisper.cpp) 1.8.2、[base-q5_1](https://huggingface.co/ggerganov/whisper.cpp) |
| 軽量応答 | 127.0.0.1:23866 | [llama.cpp](https://github.com/ggml-org/llama.cpp)、[Qwen3-0.6B-Q8_0](https://huggingface.co/Qwen/Qwen3-0.6B-GGUF) |
| 本回答 | 127.0.0.1:23865 | llama.cpp、Muse Glimmer 1.5 30B IQ3_XXS |

起動例（パスとモデルは環境に合わせる）:

    voicevox_engine --host 127.0.0.1 --port 50021 --cpu_num_threads 2
    whisper-server --host 127.0.0.1 --port 50023 -m ggml-base-q5_1.bin -l ja -t 3 -ng
    llama-server -m Qwen3-0.6B-Q8_0.gguf --host 127.0.0.1 --port 23866 --jinja -c 1024 -t 3 -ngl 0
    llama-server -m muse.gguf --host 127.0.0.1 --port 23865 --jinja -c 1536
    python gateway/stackchan_hybrid.py --listen-host 192.168.50.10 --device-ip 192.168.50.20 --port 50022

最後の行だけLAN待受。例のIPを実機に合わせ、OSファイアウォールもCoreS3のIPから中継TCPポートへのみに制限する。IPによる制限は機器認証の代わりではない。ルーターで外部公開しない。IPを固定する場合は自分のネットワーク設定と重複を確認する。Whisperの --convert は使わない。標準のWAVメモリ処理を使う。
Windowsでサインイン時に起動したい場合は、上記のサービスを通常権限で起動する自分用ランチャーをスタートアップに登録。WindowsのサインインやUACを回避する設定は不要。

## ファームウェア

1. [Xenoah/stackchan-codex](https://github.com/Xenoah/stackchan-codex) の v1.1.5（6b8739cdc24fdd9830f6e28d69dc331c9c9babcb）を作業コピーに用意。
2. hybrid.patch を作業コピーのルートで適用する。コマンドは git apply <このリポジトリ>/firmware/stackchan-v1.1.5-hybrid.patch。
3. firmware/hybrid_local_config.example.h を作業コピーの include/hybrid_local_config.h にコピーし、中継のIP/ポートを指定。これはGitの追跡対象外。
4. PlatformIOの m5stack-cores3 環境でビルド。型式を確認し、元のファームをバックアップしてから書き込む。
5. 本体の設定画面で同じTTS Host/Port・voicevox_compatibleを指定。自動開始を選ばない場合、下端からスワイプしてSTART TALK。

起動時のマイク開始を明示的に有効化するには STACKCHAN_AUTO_TALK を1にする。無操作の校正待ちタイムアウトではサーボを動かさない。

## 計測と検証

合成した日本語音声1本をミニPCで入力し、受信からFast相づち約1.1秒、Muse本回答約6.5秒。同一ターンで両処理が重なった。録音・Wi-Fi・スピーカーを含む実測ではない。端末や発話内容で変動する。
開発機でブート後に待機→聞き取りへ移ること、実機のFast相づち経路を確認。別環境でのWindows再起動、自動開始キャンセル後の再接続、静かな発声での感度は別途確認する。

    python -m unittest discover -s tests -v

ライブラリとモデルの配布条件は各配布元に従う。ベースFWの第三者通知は元リポジトリの THIRD_PARTY_NOTICES.md を参照。本リポジトリは録音・モデル・依存バイナリ・実機設定を同梱しない。


## LCD表示・C制御の試作

[差分描画とC制御の試作](firmware/lcd-motion/README.md)。Muse素材と実機用バイナリは非同梱。C制御は模擬試験用で、実機の会話処理には未統合です。
