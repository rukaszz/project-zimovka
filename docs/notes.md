# NOTE

雑多なメモ書き．「こうした理由」を記述する．

## 環境や構成，設計の意図のメモ

### 2026/06/23

includeディレクトリの下にzimovkaディレクトリを切って，その下に各種のヘッダファイルを管理するディレクトリを置くようにした．これによって名前空間の衝突等を避けられる．また，公開/非公開を切り分けられたり，インクルードパスのスタイル統一，パッケージ化などのメリットがあるらしい．

### 2026/06/24

#### コーディングスタイルについて

前回の2D横スクロールアクションゲームでは，命名規則が曖昧なまま進めていたので，次の方針で進める．基本的にはGoogleのスタイルガイドを参考にする．

| カテゴリ | 規則 | 例 |
| :---: | :---: | :---: |
| クラス名 | PascalCase | Application, SdlContext |
| 関数・メソッド | PascalCase | Run(), ProcessEvents(), CapFrameRate() |
| ローカル変数 | snake_case | fixed_delta, frame_start_ms |
| privateメンバ変数 | snake_case_ (末尾アンダースコア) | running_, renderer_ |
| static constexpr 定数 | UPPER_SNAKE_CASE | TARGET_FPS, FRAME_DELAY_MS |
| 名前空間 | snake_case | zimovka |
| enum class の値 | PascalCase | Action::MoveLeft, Action::Count |

なお，定数のプレフィックスに"k"をつけるスタイルは使用しない．
定数はアッパースネークケースを採用する．

なお，getter/setterなどのアクセサは判断に迷う部分もあるが，現状は関数名のパスカルケースに従う．
意味を明示するべく，`GetRaw()`などを使用することも考慮したが，現状の`get()→Get()`に修正する方針で進める．

##### 2026/09/22追記

前方宣言について．原則使用しない．Googleスタイルガイドにもあるとおり，依存関係が不透明になるためである．

### 2026/06/27

#### 入力ビットマスク

入力システムはビット演算をベースに0/1で進める．
これによってリプレイ時は0/1のストリームを流すことで再現可能．ランダムはseed固定で対応できる想定．

Action(プレイヤーが取れる操作)

```cpp
/**
 * @brief プレイヤーが実施できる操作
 * 
 */
enum class Action : std::uint8_t{
    MoveUp, 
    MoveDown, 
    MoveLeft, 
    MoveRight, 
    Slow, 
    Shoot, 
    Bomb, 
    Pause, 
    Quit, 

    Count,  // ガード用※実操作ではない
};
```

Actionのビットマスク：

```cpp
static inline constexpr std::uint32_t ActionBit(Action act){
    /**
     * Actionの値を8ビット(符号なし)整数に変換
     * 左シフトで8ビット整数を表現する位置に1を立てる
     * 例：act=MoveLeft→static_cast<std::uint8_t>(act)=2
     * → 1u << 2 となるので左へ2移動するので，8ビット表記すると0b00000100(10進数で4)
     * ※直感的には0b0000 0010(10進数で2)にしたくなるが，0番目の要素(MoveUp)を表現する桁がないので左シフトしている 
     * */
    return 1u << static_cast<std::uint8_t>(act);
}
```

初見ではなかなか理解できないが，1をシフトさせて0b00...00(32ビット)の列に1を立てている．
例えばMoveUpならActionの第一要素なので0番目，であるなので0b00...01になる．
Bombなら7番目なので，7つシフトして，0b00... 0000 1000 0000となり，8番目が1になる．

InputStateはPOD的なデータクラスになっている．PODはCとのABI互換性が保証されたデータ構造で，ビットによって入力を表現する．

#### 代替コンストラクタ

```cpp
/**
 * @brief Bit MaskからInputState型オブジェクトを作成する
 * コンストラクタを介さず外部からBit Maskを渡してInputStateを作れる
 * いわゆる代替コンストラクタ
 * 
 * @param held_bits 
 * @param pressed_bits 
 * @param released_bits 
 * @return InputState 
 */
static InputState FromBits(
    std::uint32_t held_bits, 
    std::uint32_t pressed_bits, 
    std::uint32_t released_bits 
) noexcept 
{
    InputState state;
    state.held_bits_ = held_bits;
    state.pressed_bits_ = pressed_bits;
    state.released_bits_ = released_bits;
    return state;
}
```

FromBitsは静的ファクトリ関数というコンストラクタ的な関数．InputStateインスタンスを返す生成メソッドである．
InputState型変数に各状態の変数を代入して返している．値で返しているが，コンパイラがRVO/NRVOの戻り値最適化をしてくれる．
外部からビットマスクを渡して，直接敵にInputStateを作れるこの仕組みは，コンストラクタ代替(named constructor idiom)という．
オブジェクトを生成する直感的なメソッドであり，初期化を制約を加えつつ実装できる．つまり，コンストラクタの複雑なオーバーロードを減らせる．

#### ブレゼンハムのアルゴリズム

PrimitiveRendererという単純な図形を描画するクラスがある．
このクラスでSDLの線分描画関数を用いて円の描画を実装した．
古典的なアルゴリズムとしてブレゼンハムのアルゴリズム(中点円のアルゴリズム)がある．
本来のブレゼンハムのアルゴリズムは円の1/4や1/8のみピクセル格子上で描画し，のこりは対称性を利用してコピーし円を近似するアルゴリズムである．
ここではもっと単純に，線分を積み重ねて円を表現しているのでプレゼンハムのアルゴリズムは使っていないが，参考としてメモする．

```cpp
/**
 * @brief 塗りつぶし円描画
 *
 * 中点円アルゴリズム(ブレゼンハムのアルゴリズム)で水平ラインを積み上げて塗りつぶす．
 * r^2 - dy^2 の平方根でその行の横幅を求めSDL_RenderDrawLineで描く
 * 整数の演算のみで線分を描くので高速
 *
 * @param cx 中心X座標(ゲーム座標)
 * @param cy 中心Y座標(ゲーム座標)
 * @param radius 半径(ピクセル)
 * @param color 描画色
 */
void zimovka::PrimitiveRenderer::DrawFilledCircle(float cx, float cy, int radius, SDL_Color color){
    // 色設定
    SetColor(color);
    // intキャスト
    const int icx = static_cast<int>(cx);
    const int icy = static_cast<int>(cy);
    const int r2  = radius * radius;
    // y座標の最小値(-r)からy座標の最大値(r)まで増加させる
    for(int dy = -radius; dy <= radius; ++dy){
        // 0〜r2〜0のように増加するx座標
        const int dx = static_cast<int>(std::sqrt(static_cast<float>(r2 - dy * dy)));
        // 中心(icx, icy)から±dx，±dyの線分を円の下から上へ(積み上げて)塗りつぶすように描いて，円を近似する
        SDL_RenderDrawLine(renderer_, icx - dx, icy + dy, icx + dx, icy + dy);
    }
}
```

例として，$2*2$の円を考えてみる．中心点は任意の(x, y)で良い．ここでは(0, 0)とする．
dx, dyは線分を描画するための変数であり，この変数を用いて下から上へ積み上げるように線分を描画して円を描く．
次のフローで描画が実施される：

1. dy = -2なので，dxは$(2*2)-2*2=0$．よって{x1, y1, x2, y2}: {0, -2, 0, -2}の線分を描く
2. dy=-1なので，dxは$4 - (-1)*(-1)=3$．よって{x1, y1, x2, y2}: {-3, -1, 3, -1}の線分を描く
3. dy=0なので，dxは4．よって{x1, y1, x2, y2}: {-4, 0, 4, 0}の線分を描く
4. dy=1なので，dxは$4 - 1*1=3$．よって{x1, y1, x2, y2}: {-3, 1, 3, 1}の線分を描く
5. dy = -2なので，dxは$(2*2)-2*2=0$．よって{x1, y1, x2, y2}: {0, 2, 0, 2}の線分を描く

これで中心が最長で，上下に行くほど短くなる線分によって円が表現される．

### 2026/06/28

#### Vec2の定義

2次元ベクトルの構造体を定義した．コンストラクタ，汎用メンバ関数(Length()など)に加えて，演算子オーバロードを実装している．
複雑なものではなく，単なるベクトル演算の計算方法に準ずるように演算子の振る舞いを定義しているだけである．

1点注意したいのは，$k * Vec2$という計算である．これは左辺(左オペランド)がVec2ではないため，メンバとして演算子を定義できない．なお，右辺がスカラの場合はメンバに定義できる．
これは定義的にも正しいと言える．理由として，左オペランドがVec2の場合の演算子の定義は，Vec2の振る舞いの定義と言える．しかし右オペランドがVec2の場合は，むしろ外部から見たVec2の操作に近い．ゆえにメンバとして定義できない．

そこで実装する場合はfriend修飾子を用いる方法があり，これによって外部からVec2を直接触ることができている．なお今回の`Vec2.hpp`ではクラス(struct)外に定義するしている．その場合は振る舞いをメンバ実装に委譲する形になる：

```cpp
inline Vec2 operator*(float s, const Vec2& v){
    return v*s;
}
```

つまり交換して$k*Vec2$を$Vec2*k$にするのである．
これはメンバ外ではあるが，ADL(Argument Dependent Lookup)というC++名前解決ルールに従って，関数呼び出し時に自動的に関数を探索される．コーニッグ探索(Koening lookup)ともいう．これによって，明示的なusing, 完全修飾名を記述しなくても適切な関数を見つけられる(ことがある)．

通常のC++の名前解決ルールは，まず呼び出し場所のスコープを探して，その外側へと順に範囲を広げる．ADLはその際に，呼び出しの引数型に関連付けされた名前空間(例：型が定義された名前空間，基底型の名前空間など)を探す．

上記の右オペランドの例では，Vec2の定義を探しても計算方法は見つからないが，Vec2に関連する名前空間の検索で，Vec2.hpp内が探索され，構造体外で定義された`operator*`を見つけられる，という動作になる．

非常に参考になるQiitaの記事：

[Vec2クラスを作る](https://qiita.com/Reputeless/items/96226cfe1282a014b147)

※0除算の取り扱いの考慮が必要

### 2026/06/29

PlayerSystemやBulletに，SDL_Colorのためだけに`<SDL2/SDL.h>`をインクルードするのは重たいので，SDL_Colorと同様の定義を持つColor.hppを定義している．

### 2026/06/30

BulletSystemのコンストラクタについて．
コンストラクタではreserve()ではなくresize()を使用している．
これには理由があり，簡単に言うとreserve()ではbegin()とend()が同じ位置を指してしまう．

詳しく言うと，reserve()とresize()は挙動が違う．reserve()で10の容量(capacity)を確保したとき，begin()とend()は同じ位置を指している．つまり，size()==0であり，10個分の容量が確保されているだけ，の状態．

一方resize()は10の容量を確保すると，end()は10(末尾の要素の1つ先)を指す．つまり0〜9の添字が使える配列であり，空の箱を10個用意したような状態となる．そのため，size()==10である．

重要な挙動として，reserve()したあとのpush_backは使用済み要素の次に要素が入る．つまりリスト末尾に追加されていく．resize()は末尾に追加される．すべてのactive==falseの弾を用意するという目的には，resize()が適している．

余談だが，v.reserve(5)をして，v.push_back(10)をした際に，v[3]とかすると空の要素にアクセスしてUB(未定義動作)となる(size()==1である)．
v.resize(5)をして，v[4]をしてもOK．なお，v.resize(n)を実行すると，n回コンストラクタが呼ばれる．

非常に参考にサイト：

[resize vs reserve](https://suzulang.com/c-stdvector-resize%E3%81%A8reserve%E3%81%AE%E9%81%95%E3%81%84-%E5%8A%A0%E7%AD%86%E4%B8%AD%EF%BC%9F/)

### 2026/07/01

#### 円同士の衝突について

円同士の衝突とは2つの円の外縁が交差したら衝突とみなす．そのために必要なのは中心位置である．中心座標と半径を用いて円の交差を判定する．

```text
      円a          円b
<-r1->         <r2>
|-----・-----| |---・---|
       <-----d----->
```

2つの円aとbがちょうど接している状態を考える．これは交差ぎりぎりのエッジケースである．この中心座標aとbの間の距離dを考えると，r1+r2という円aとbの半径の和に等しくなる．
逆に言えば，aとbの距離`d`が`r1+r2`より小さければ，円が交差しているといえる．

円aとbの中心座標の距離dの求め方は2つのベクトルのノルムなので，$\sqrt((x2-x1)^2 + (y2-y1)^2)$という式は2乗すれば平方根が消える．
よって，$d < r1 + r2$という式は，$d^2 \leq (r1 + r2)^2$あるいは$|d|^2 \leq (r1 + r2)^2$と等価であり，平方根ではなく四則演算で交差を高速に判定できる．

なお，不等号の違いもある．$\leq$を用いる場合は円同士の接触も交差と判定する．また，$<$の場合は円同士の接触は衝突とはならない．浮動小数点の誤差や見た目の判定を考えると，等号を含めるのが一般的のようである．また，イプシロンのような小さい誤差吸収用の変数を含める調整も聴きやすい．

#### 高速な衝突判定

ゲームの更新に合わせた衝突判定は，1フレームごとに行われるという特徴がある．
そのため，1フレームで大きく弾が移動した場合，衝突判定をすり抜けるトンネリングが生じる可能性がある．
この事象にしっかりと対応しようと思った場合，円の動く方向を考えたベクトル演算，連続的な未来の座標を用いた演算も必要である．
これは非常に高コストな演算であるが，zimovkaでは不要であると考える．理由としては次の通り．

まずトンネリングが発生する条件：

トンネリングする弾速px/s = (player.radius + bullet.radius) \* 60fps(≒0.016s) = (4 \* 4) \* 60 = 480px/s

つまりプレイヤーの当たり判定4px，弾の当たり判定4pxの場合，1フレームで480px/sも移動する弾速でなければならない．
480 / 60 = 8px/frameの移動速度であり，現状の接触判定ならすり抜けは理論値ならありえる，という感じである．
現在の設計に照らし合わせて，弾速は480px/s以下，安全マージンをとって，300px/sくらいにするのが良さそうである．

またUXの視点で見れば，480px/sの弾速は視認性が悪く，プレイヤーにとって不親切な弾である．
zimovkaのゲームデザインでは，視認性の悪い弾はなるべく使用しない方針であるから，
基本的には上記の単純な円の計算がパフォーマンス面を考慮して良いと考える．

今後実装する場合は，移動を考慮した判定が必要になりコストが高いため，特定の弾のみ別途判定するという局所的な使用に使われる．

参考書籍：実例で学ぶゲーム3D数学(オライリー・ジャパン，オーム社)

### 2026/07/04

DebugOverlayについて．性能試験のために1200発の弾を一気に描画する処理を実装．当初は実装方法が悪く，都度1200発を走査してactiveな弾を補充する方法で実装していた．このときのDebugStatsは次の通り：

| 項目 | 平均値 | 備考 |
| :---: | :---: | :---: |
| frame | 6~7ms | キャラクタ移動時は，一時的に11ms弱くらい |
| update | 4〜5ms | キャラクタ移動時は6〜7msくらい |
| render | 平均1〜2ms | キャラクタ移動時もそこまで増加せず |
| bullets | 1200 / 1200 | 値はほぼ一定 |
| collision | 1200 checks | 値はほぼ一定 |

updateが非常に重たい．全体として，60fpsの維持にはまだ余裕があるが，画像や音声などを取り扱ったりすればギリギリになることが予測される．

原因は複数個あるが，まず第1は弾生成の非効率なループである．メインループ内で更に1200回のループが走っているために，パフォーマンスが悪かった．また，デバッグ情報の描画もSurface/Textureの生成・破棄をループのたびに実装しており，そこもパフォーマンスに影響している．

そこで描画するデバッグ情報を見直し，平均値・最大値を用いて収集する情報を区分した．さらに描画処理も0,25秒に1回として，Surface/Textureの生成処理を減らした．しかしこれによって，デバッグ情報の描画処理がチラつくようになったので，修正が必要である．

現状はDebugビルドのみ計測しているが，余力があればReleaseビルドも計測したい．

チラつく画面から読み取ったデータは次の通り：

| 項目 | 平均値 | 最大値 | 備考 |
| :---: | :---: | :---: | :---: |
| frame | 16.64ms | 16.65ms | 1フレームの値 |
| process | 1.5ms | 2.5ms | キャラクタ移動時は+1msくらい(当たり判定の弾の描画などが発生するため？)．ただCPUのジョブの影響が大きそう |
| update | 0.12ms | 0.2ms | キャラクタ移動時もそこまで増加せず |
| render | 1ms | 2.0ms | 弾が最大数のとき，若干増加 |
| steps | 1 | 1 | 1で安定 |
| bullets | 徐々に減少する | 1200 | 値はほぼ一定 |
| collision | 徐々に減少する | 1200 | 値はほぼ一定 |

### 2026/07/06

#### string_viewについて

string_viewはTextTextureで用いている．これはstringの参照を得る機能で，stringのコピーが発生せず早い．
ただし文字列の終端が`\0`であるかは保証されておらず，SDLのAPIへ渡す場合は注意が必要である．

```cpp
// 更新関数 (テキストが変化した場合のみSurface/Textureを再生成)
bool Update(
    SDL_Renderer*    renderer,  // 所有しない
    TTF_Font*        font,      // 所有しない
    std::string_view text,      // 所有権を持たない文字列参照
    zimovka::Color   color      // zimovka::Color (SDL_Colorへの変換は内部で実施)
);
```

難しいのは，この段階では問題にならないことである．`std::format`は終端が`\0`であることが保証されており，
string_viewによる処理の軽量化はむしろ正しいといえる．
しかしTextTextureは今後，スコア表示などに活用することを見越した汎用的になクラスである．
汎用性を重視するなら，string_viewを用いないほうがよく，またSDLのAPIへ渡すことを考えたらstringで渡したほうが安全である．
よって，string_viewを使うことは避ける方針にする．

#### InputSystemと複数キー割当

InputSystemはキーが押された，離れたを1bitのON/OFFで管理している．しかしこの場合，2つのキー割当がなされている操作を実施すると，意図しない動作となる可能性がある．

具体的には，Wキーと上矢印キーの同時押しがわかりやすい．Wキーを押下して，MoveUpが`1`となる．そこで上矢印キーを押すと，bitはそのまま`1`である．ここでWキーを離すと，キーが離れたので-1されbitは0になる．よって，上矢印キーを押しているにもかかわらず，Playerは前進を止めてしまう．

これは0/1管理に対して複数キー割当を考慮していないために発生する．
そこで，押された/離れたをカウントする配列を用意して対応する．

```cpp
/**
 * @brief 同一Actionに複数キーが割り当てられている場合の参照カウント
 *
 * 例: LSHIFT/RSHIFTは両方Action::Slowにマッピングされる
 * hold_count_[Slow] == 2 → どちらかが離れても解除しない
 * hold_count_[Slow] == 0 になって初めてheld/releasedを更新する
 */
std::array<std::uint8_t, ACTION_COUNT> hold_count_{};
```

この配列は複数キー(e.g. W/↑)が押されたら+2として，逆に全て離れたら-2することで，押された/離れたを管理する．キー操作時に呼ばれる関数に対して，配列で増減を実施する処理を加える．

```cpp
/**
 * @brief キー押下時のInputState制御関数
 *
 * 同一Actionに複数キーが割り当てられている場合は参照カウントで管理する
 * 例: LSHIFT + RSHIFT → Action::Slow
 *   LShiftを押す  : hold_count[Slow] == 0 → SetHeld(true), SetPressed
 *   RShiftも押す  : hold_count[Slow] == 1 → カウントのみ増加
 *   LShiftを離す  : hold_count[Slow] == 1 → カウント減，まだ1なので held は維持
 *   RShiftを離す  : hold_count[Slow] == 0 → SetHeld(false), SetReleased
 *
 * @param scancode
 * @param repeat  event.key.repeat != 0 なので押され続けている→trueになる
 */
void InputSystem::HandleKeyDown(SDL_Scancode scancode, bool repeat){
    // キーリピートなら無視する※連続発火防止
    if(repeat){
        return;
    }
    // Actionにマッピングする
    zimovka::Action act;
    if(!MapKeyToAction(scancode, act)){
        // マッピングできないキーなら即return
        return;
    }
    // 押されたキーに対応するインデックス取得
    const auto idx = static_cast<std::size_t>(act);
    // 同じActionの最初の押下時(押下カウントが0)のみpressed + heldをセット
    if(hold_counts_[idx] == 0){
        // 前フレームで押されていなければ(heldでなければ)Pressed
        if(!state_.IsHeld(act)){
            state_.SetPressed(act);
        }
        state_.SetHeld(act, true);
    }
    // 押されたカウント+1
    ++hold_counts_[idx];
}

/**
 * @brief キーが離れたときのInputState制御関数
 *
 * hold_count_が0になって初めてreleased + heldクリアをセットする
 *
 * @param scancode
 */
void InputSystem::HandleKeyUp(SDL_Scancode scancode){
    // Actionにマッピング
    zimovka::Action act;
    if(!MapKeyToAction(scancode, act)){
        // マッピングできないキーなら即return
        return;
    }
    // 押されたキーに対応するインデックス取得
    const auto idx = static_cast<std::size_t>(act);
    // 押されたカウントが1以上なら-1
    if(hold_counts_[idx] > 0){
        --hold_counts_[idx];
    }
    // 同じActionに対応する全キーが離れた時のみheld解除 + released
    // ex) wキー+↑キーでwキーを離しても上方向へ移動させるため
    if(hold_counts_[idx] == 0){
        state_.SetHeld(act, false);
        state_.SetReleased(act);
    }
}
```

これによって既存の1bitのマスクによる設計はそのままで，内部カウントを追加して対応できた．こうすると，リプレイを0/1のビットマスクで対応する当初の想定が崩れない．

余談だが，ウィンドウのフォーカスが離れた際にキー押下状態のまま担ってしまうという状況が発生する可能性がある．
そのため，SDLの`SDL_WINDOWEVENT_FOCUS_LOST`を用いて，ウィンドウが非活性になったらキーの状態をリセットする処理を加えている．

```cpp
/**
 * @brief キー押下イベント処理(ProcessEvents()で呼ばれる)
 *
 * @param event
 */
void InputSystem::HandleEvent(const SDL_Event& event){
    // キー押す/離すの操作に応じて関数を呼ぶ
    if(event.type == SDL_KEYDOWN){
        HandleKeyDown(event.key.keysym.scancode, event.key.repeat != 0);
    } else if(event.type == SDL_KEYUP){
        HandleKeyUp(event.key.keysym.scancode);
    } else if(event.type == SDL_WINDOWEVENT &&
              event.window.event == SDL_WINDOWEVENT_FOCUS_LOST){
        // フォーカス喪失時はSDL_KEYUPが届かないため手動で全状態をリセット
        // 参照カウントの整合性を保つためhold_counts_もリセット
        state_.ClearAll();
        hold_counts_.fill(0);
    }
}
```

### 2025/07/08

#### 物理キーボードの状態

SDLはキーリピートを正しく判別できるので，repeatをチェックすれば通常は問題ない．しかしウィンドウからのフォーカスが外れた場合などで，repeatではないKEYDOWNが2回来た場合，キーのカウントが壊れる可能性がある．複数キー対応とキー押下カウントを実装している以上，なるべく堅牢な設計にする必要がある．

Actionに対応する参照カウントとは別に，物理キーボードの押下状態を確認するための`physical_key_held_`を導入した．

```cpp
std::array<bool, SDL_NUM_SCANCODES> physical_key_held_{};
```

これは物理キーボードが押された，押されていないを管理する配列であり，例えばMoveUpに対応するキーが押下状態である，とtrueになり，謳歌されていなければfalseである．
こうすると物理キーボードの押下状態を確認できるため，物理キーボードが謳歌されているのに(repeatではない)当該KEYDOWNの入力を受け取ったとしても，その入力を弾くことができる．

```cpp
void InputSystem::HandleKeyDown(SDL_Scancode scancode, bool repeat){
    // キーリピートなら無視する※連続発火防止
    if(repeat){
        return;
    }
    // Actionにマッピングする
    zimovka::Action act;
    if(!MapKeyToAction(scancode, act)){
        // マッピングできないキーなら即return
        return;
    }
    // 押されたキーに対応する物理的なキーのインデックス取得
    const auto key_idx = static_cast<std::size_t>(scancode);
    // 想定外の物理キーボードのscancodeは無視
    if(key_idx >= physical_key_held_.size()){
        return;
    }

    // 物理キーから同一のキー(非リピート)の入力があったら無視する(すでに押されているので)
    if(physical_key_held_[key_idx]){
        return;
    }

    // 物理キーが押されている → true
    physical_key_held_[key_idx] = true;

    // Actionに対応するインデックスを取得
    const auto action_idx = static_cast<std::size_t>(act);

    // 同じActionの最初の押下時(押下カウントが0)のみpressed + heldをセット
    if(hold_counts_[action_idx] == 0){
        state_.SetPressed(act);
        state_.SetHeld(act, true);
    }
    // 押されたカウント+1
    ++hold_counts_[action_idx];
}
```

#### TextTextureのキャッシュ変更

TextTextureは汎用的なクラスなので，現状はDebug用だがより汎用性を持たせるべくキャッシュ等を見直した．

```cpp
// 毎フレーム更新しないためキャッシュする
SDL_Renderer* cached_renderer_ = nullptr;
TTF_Font*     cached_font_ = nullptr;
std::string   cached_text_;
Color         cached_color_{};
```

これによって若干キャッシュ判定の条件式が煩雑になるので，Colorクラスの比較演算子をオーバーロードしている．
直感的な比較操作のオーバーロードであり，問題は発生しない想定である．
なお，`= default`を使用したデフォルト比較演算子はC++20から使用可能になった機能である．

```cpp
#ifndef ZIMOVKA_RENDERING_COLOR_HPP_
#define ZIMOVKA_RENDERING_COLOR_HPP_

#include <cstdint>

namespace zimovka{

/**
 * @brief SDL_Colorへに依存を排除するための独自定義Color
 * RGB+alphaを持ち，0〜255の範囲をとり得る
 * 安全性のため，デフォルト値で255を与える
 */
struct Color{
    std::uint8_t r = 255;
    std::uint8_t g = 255;
    std::uint8_t b = 255;
    std::uint8_t a = 255;
    // 比較演算子==のオーバーロード
    constexpr bool operator==(const Color&) const noexcept = default;
};

}   // namespace zimovka

#endif  // ZIMOVKA_RENDERING_COLOR_HPP_

```

### 2026/07/10

#### GoogleTestの導入

ゲームの基礎的部分はある程度完成したため，GoogleTestを導入してテストを実施した．
構成としては，`src`ディレクトリ配下に`tests`ディレクトリを用意して，そこにテスト用`CMakeLists.txt`と，テストコードを配置する構成にしている．コンパイルを実施すると，`bin`ディレクトリに`zimovka_tests`が生成される．

なお，なるべく環境が汚れ内容にしており，GoogleTestsは`FetchContent`で取得するようにしている．

```CMake
# GoogleTestをFetchContentで取得(システムを汚染しない)
include(FetchContent)
# GithubからGoogleTestをダウンロードしてビルド対象に取り込む
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.14.0
)
# Windows向け: ランタイムDLLの設定を統一する
# DDL版C Runtimeを強制し，親プロジェクトのコンパイラ・リンカの設定を上書きするのを防ぐ
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)
```

テスト対象はこの6つ：

| ファイル | 概要 |
| :---: | :---: |
| tests/test_vec2.cpp | Vec2の実装全体をテスト |
| tests/test_input.cpp | InputStateを中心にテスト |
| tests/test_bullet_system.cpp | Spawn()周りを中心にテスト |
| tests/test_player_system.cpp | 移動とclamp処理をテスト |
| tests/test_collision.cpp | Intersects + CollisionSystemをテスト |
| tests/test_debug_accumulator.cpp | 値の累積処理をテスト |

### 2026/07/14

#### RunRecorderの導入

ゲーム実行時の入力を記録するRunRecorderを実装した．
InputStateの設計当初から明示している通り，ビットによる0/1でキーが押された/押されていないを管理する．リプレイ時はフレームごとの0/1ビットを流し込んでリプレイを実施する．

RunRecorderはそのビットを格納するクラスである．RunRecord構造体にリプレイ用の情報を格納する．プレイ時とリプレイ時で環境が異なると，リプレイが正確に再生されないため，ヘッダ的な情報を付加している．
例えばフォーマットのバージョン，ゲームのfps，ランダムシードなどである．

```cpp
/**
 * @brief リプレイで用いるゲーム開始〜終了までの記録
 * 
 */
struct RunRecord{
    std::uint32_t format_version = RUN_RECORD_FORMAT_VERSION;   // フォーマットのバージョン(リプレイ時の判別用)
    std::uint32_t simulation_hz = 60;   // 記録時のゲームの想定fps
    std::uint32_t random_seed = 0;
    bool frame_limit_reached = false; // 記録の終了地点を示す

    std::vector<RecordedInputFrame> frames;
};
```

実装はシンプルで，`Start()`で記録を開始し，`Record()`でビットを記録していく．そして`Stop()`で再生を停止する．

プレイ中の入力は何でも記録してはいけない．Quit/Pauseなどの操作はゲームを止める操作であり，ゲームプレイには直接関係しないため，記録してはいけない．そのため，ビットマスクを実装するが，このビットマスクはブラックリスト方式ではなくホワイトリスト方式である．
理由としては，未定義の入力や，新しいKEY→Actionのマッピングが追加された際の意図しない記録を防止することができるためである．

また，記録用のvectorはデフォルトで72,000frameを記録する．ヒープ領域の確保を防ぐために`Start()`時に72,00frame分確保する．MAXで記録したとしても，1frameで`uint_32_t`3個なので，900KiB弱(864KiBくらい？)であり，問題ない．

### 2026/07/16

#### PlayerWeaponSystemの設計

zimovkaのゲーム性の根幹をなす部分である，連射して敵を倒さないというゲームデザインの核である，弾発射システムへ取り掛かる．
連射防止のクールダウンやリロードなどの設定値が多く存在する一方，それら状態を管理する必要がある．
そのため，PlayerWeaponSystemでは，Config/Stateでヘッダファイルを分離した．クールダウンやリロードの時間など静的な情報はConfigに記述し，現在リロード中か，などの状態はStateで管理する．

#### PlayerWeaponSystemとTick

弾を撃つ，リロードするという想定で設計していく．これら動作にはクールダウンが存在するが，クールダウンは時間で実装しない．つまり，0.5s経過したらリロード完了，というような実装にはしないということである．

理由としては，リロードなどの処理はゲームのアニメーションのように実世界の経過時間基準ではなく，ゲーム内の更新などの回数に即しているべきであるからである．そこで利用するのが，Tickという概念である．

Tickはゲームのループ1回分を表す単位であり，`Application::Run()`内部にあるメインループが1周すると，1 tickとなる．これは固定間隔であり，再現性が高い．

例えばリロード処理が0.5sかかるとする．更新処理の遅延でゲームループが通常よりも遅く0.5秒以上かかってループしたとき，ゲーム世界はほとんど更新されていないが，すぐに弾が撃てる状態になることが考えられる．これはプレイヤーの感覚にそぐわない状態である．しかしTick管理であれば，どれだけゲームループが遅延しようとも，例として5回ループが回らなければ，リロードは終わらない．つまりゲームの更新に同期した処理が実現できる．

つまり，ゲームループを基準とした固定の更新間隔がTickであり，実世界の経過時間よりも安定して再現性に富み，ゲームロジックの実装に向いているのである．

### 2026/07/20

#### UpdatePilelineの実装

前作のTheMysteriousForestのころから，Updateの順序を厳格に固定する必要が出てくる．そこでZimovkaでは，Updateの固定化をUpdatePilelineというクラスで管理することにした．

Updateの優先順位を導入した厳格なスケジューラの導入はコストが高く，現状は必要ではないことから見送った．UpdatePilelineは多くのサブシステムを管理している管理用のクラスである．各サブシステム間のやり取りはイベントを通して行われる．例えばCollisionSystem::ResolveCollision()はplayer_hitを通じてプレイヤーが弾にあたったかを確認する．

### 2026/07/22

#### EnemySystemについて

当初はEnemyは矩形による当たり判定を実装していた．初期実装であることから矩形がそのまま当たり判定であることは自然であった．しかし開発が進みスプライトシートによって敵キャラクタを描画することを考えると，矩形は無駄が多くなる．また，矩形vs円はどちらもプリミティブな図形だが，別の当たり判定を用いることになりコストがかかる．

Enemyの実装を見直し，「見た目」は矩形としてサイズで管理しつつ，当たり判定はたま受け用のhurtbox，プレイヤー接触用のcontactの2つを用意した．これによって．大きなボスなどの敵は円を複数個組み合わせて表現できるようにしている．

```cpp
#ifndef ZIMOVKA_SYSTEMS_ENEMY_ENEMY_HPP_
#define ZIMOVKA_SYSTEMS_ENEMY_ENEMY_HPP_

#include <cstdint>

#include "zimovka/core/Vec2.hpp"

namespace zimovka{
/**
 * @brief 敵のデータ構造(コンポーネント)
 * 
 * 当たり判定(hurtbox)は円で管理し，大型の敵は円の組み合わせで表現する
 */
struct Enemy{
    // 活性/非活性で管理
    bool active = false;
    // ゲーム上の中心座標/速度
    Vec2 position{0, 0};
    Vec2 velocity{0, 0};
    // 描画用サイズ(描画時のみ左上座標で管理する)
    Vec2 render_size{32.0f, 32.0f};

    // 自機弾を受けるhurtbox
    Vec2 hurtbox_offset{};
    float hurtbox_radius = 13.0f;

    // Playerとの接触判定用円
    Vec2 contact_offset{};
    float contact_radius = 10.0f;

    std::int32_t hp = 1;
};

}   // namespace zimovka

#endif  // ZIMOVKA_SYSTEMS_ENEMY_ENEMY_HPP_

```

#### zimovkaの当たり判定

現状は次の通りで確定：

- Player vs EnemyBullet
  - 円 vs 円
- PlayerBullet vs 通常Enemy
  - 円 vs 円
- Player vs 通常Enemy本体
  - 円 vs 円：hurtboxとは別のcontact circle
- PlayerBullet vs 横長・大型Enemy
  - 円 vs 矩形、または円 vs 複数円
- PlayerBullet vs Boss
  - 円 vs 複数円
- 画面外判定
  - 描画サイズ由来のAABB

#### EnemySystemの実装

EnemySystemはactive/inactiveによるAoSな管理を実施している．
activeな数は`active_count_`という変数で管理する．activeで+1，inactiveで-1となる．この管理を厳格に実装できれば，getterである`CountActive()`は$O(1)$で済む．

また，Enemyがダメージを受ける際に呼ばれる`TakeDamage()`は，The Mysterious Forestの処理を踏襲し，戻り値で状態を判断することができるようにしている．

その他，`Spawn()`は引数にEnemyへセットするべきデータを渡す必要がある．そのため，引数の数がどんどん増加することが予測される．`EnemySpawnParams`のような構造体で管理することを検討している．

```cpp
#ifndef ZIMOVKA_SYSTEMS_ENEMY_ENEMYDAMAGERESULT_HPP_
#define ZIMOVKA_SYSTEMS_ENEMY_ENEMYDAMAGERESULT_HPP_

namespace zimovka{

/**
 * @brief TakeDamageに対する結果用enum
 * 
 */
enum class EnemyDamageResult{
    InvalidTarget, 
    Damaged, 
    Destroyed, 
};

}   // namespace zimovka

#endif  // ZIMOVKA_SYSTEMS_ENEMY_ENEMYDAMAGERESULT_HPP_
```

### 2026/07/25

#### 当たり判定の伝搬

当たり判定はCollisionSystemが担っているが，当該システム内で完結させると，外部のシステムは衝突の結果を知れずSEなどを鳴らせない．そのため，外部へ伝搬するためのEnemyHitEventsを実装して外部へ伝搬させている．

EnemyHitEvents.hpp

```cpp
#ifndef ZIMOVKA_EVENTS_ENEMYHITEVENTS_HPP_
#define ZIMOVKA_EVENTS_ENEMYHITEVENTS_HPP_

#include <cstddef>

namespace zimovka{
/**
 * @brief 自機弾が敵に命中した際のイベント
 *
 * SE/スコア加算などを呼び出すためのイベント管理
 * CollisionSystem::ResolvePlayerBulletsVsEnemies()から返される
 */
struct EnemyHitEvents{
    std::size_t hit_count  = 0;  // 命中した弾の数
    std::size_t kill_count = 0;  // 撃破した敵の数
};

}   // namespace zimovka

#endif  // ZIMOVKA_EVENTS_ENEMYHITEVENTS_HPP_

```

ResolveCollisions()

```cpp
/**
 * @brief 当たり判定の処理
 * 現状はGameplayTickEventsのplayer_hitを返す
 * 
 * @return true 
 * @return false 
 */
void UpdatePipeline::ResolveCollisions(bool& player_hit_out, EnemyHitEvents& enemy_hit_out){
    // Collision判定回数の初期化
    collision_system_.InitializeStatsAtBeginTick();
    // 先に衝突処理
    // Player vs EnemyBullet
    const bool player_hit = collision_system_.CheckPlayerHitByBullets(
        player_system_.GetPlayer(), 
        enemy_bullets_
    );
    // PlayerBullet vs Enemy
    enemy_hit_out = collision_system_.ResolvePlayerBulletsVsEnemies(
        player_bullets_,
        enemy_system_
    );
    // 最後にプレイヤーの衝突の解決
    if(player_hit){
        // 衝突した場合はプレイヤーの位置を初期化(仮)
        player_system_.Initialize(
            world_width_, 
            world_height_
        );
        enemy_bullets_.Clear();
        player_bullets_.Clear();
        player_weapon_system_.Reset();
        player_hit_out = true;
    }
}
```

また，これらイベントを管理する総合的な構造体GameplayTickEventsも実装した．SEなどを鳴らす際は，こちらのイベント用構造体を参照する想定である．

```cpp
#ifndef ZIMOVKA_EVENTS_GAMEPLAYTICKEVENTS_HPP_
#define ZIMOVKA_EVENTS_GAMEPLAYTICKEVENTS_HPP_

#include "zimovka/events/PlayerWeaponEvents.hpp"
#include "zimovka/events/EnemyHitEvents.hpp"

namespace zimovka{
/**
 * @brief GamePlay中のイベントを管理する
 *
 */
struct GameplayTickEvents{
    bool               player_hit = false;
    EnemyHitEvents     enemy_hit{};
    PlayerWeaponEvents weapon{};
};

}   // namespace zimovka

#endif  // ZIMOVKA_EVENTS_GAMEPLAYTICKEVENTS_HPP_

```

### 2026/07/28

#### 複合試験(Integration/Performance tests)の導入

about_integration_tests_phase0.mdも参照のこと．

project_zimovka.mdにある通り，第零段階の技術検証として，次の基準を設けている：

> ゲームの全体的な設計・技術的な検証を行う：
> 
> - 自機描画・移動
> - 8方向移動・低速移動
> - 自機弾・敵弾の実装・描画
>   - 1000発の弾表示(性能テスト)
> - 当たり判定の実装
>   - 円の当たり判定
>   - 円の近似(矩形)の当たり判定
> - デバッグ機能の実装
> - 入力・ゲーム環境の記録処理
>   - あくまで記録
> 
> この段階では，次のステップへ進むための明確な条件を設ける：
> 
> - 弾が1000発描画されても60FPSで動く
>   - 具体例：Ubuntu 24.04 LTS の開発環境で，オブジェクトを表示・更新して平均60FPSを維持
>     - 敵弾1000発のactive
>     - 自機弾100発
>     - 敵10体
> - デバッグ情報を取得して次の情報を確認できる
>   - frame time
>   - update time
>   - render time
>   - active bullet count
> - 自機が動ける・避けられる
>   - 8方向の移動
>   - 低速移動
> - ゲーム中の各情報が収集できる
>   - 活性状態の弾
>   - 乱数seed固定
>   - 入力の記録
> - 各種オブジェクトの生成・更新・描画が安定している
> 
> ※安定とは，1フレームの平均デルタ時間が1/60秒を超えてしまい，更新待ちが累積して**update処理が遅延するようなことが無い**ことを言う

第零段階完了のために複合試験で性能試験を実施する．
※技術的な基礎の実装であることから，特に詳細に実施する必要があると考えているからである．

##### 構成

```bash
zimovka
├── integration_tests
│   │   ├── CMakeFiles
│   │   ├── test_perf_steady_phase0.cpp
...
```

単体テストと同じようにintegration_testsディレクトリを作成しソースコードを分けた．また，CMakeListsがあることからもわかる通り，複合試験用のビルドが作成される．

#### 試験内容

フェーズ0で実施するのは性能試験であり，毎tickの更新時間をチェックする．
60FPSを維持できるかを確認する，つまり16.67msを超えないかを調べることが重要である．実ゲームでは背景やサウンド・弾幕パターンの計算やUIの描画など，多様な視覚的な処理が加わるので，少なくとも25%程度のバッファは見積もっておきたい．
そのため，実際には1Tickで12.5ms以下を目標にした．

定常試験(steady)では次の内容を実施した：

- 敵弾
  - 1200発
  - 30行と40列の格子状配置
  - 移動しない
- Player
  - 座標(900, 600)
  - 当たり判定4px
  - 敵に当たらない
  - 移動しない
- 自機弾
  - 100発出現させる
    - ゲームでは100発表示する可能性は低い
  - 移動しない

### 2026/07/31

#### 乱数の導入

フェーズゼロの段階では，メルセンヌツイスタ(std::mt19937)をラップしたクラスを用いる．ただしメルセンヌツイスタは処理速度が遅いので，パフォーマンスに影響が出るようであれば，乱数の質を犠牲に速度を優先させるべく，別の乱数生成器やアルゴリズムを用いる可能性はある．
注意点として，`std::uniform_int_distribution`や`std::uniform_real_distribution`は標準ライブラリではあるが，コンパイラによって実装に差異があり，出力結果が異なる可能性がある．いわゆるアルゴリズムが数学的に厳格に定められおらず，規格として結果が定められているだけの状態．
※このクラステンプレートは，与えた変数a, bで整数を等確率(一様分布)で返すことしか定められていない．

#### modulo bias

よくある操作として，剰余演算を取って大きな数を特定の範囲に収める方法がある．乱数でこの方法を適用する場合は，一様分布への剰余演算を実施する．

例として，0〜7までの数値を0〜4までの範囲に収めることを考えると，計算式としては $N mod 5$となる．計算結果を表にまとめると次のようになる：

| n | N (mod 5) |
| :---: | :---: |
| 0 | 0 |
| 1 | 1 |
| 2 | 2 |
| 3 | 3 |
| 4 | 4 |
| 5 | 0 |
| 6 | 1 |
| 7 | 2 |

0〜7までの数字が等しく登場する(一様分布)と仮定したとき，剰余演算の結果に偏りが生まれることがわかる．0〜2の値は2回出現しているが，3, 4の数字は1回しか出現していない．
これはN(集合)が8であり，8を5で余り無く割り切れないためである．逆に言えば，Nが10(0〜9)であれば，剰余演算の結果も均等に分離する．
この偏りが，**modulo bias**である．

コンピュータでの演算にて，特にビット演算では2の累乗を使用することが多く，集合が2の累乗でなければ，このバイアスが生じることになる．

zimovkaでは，乱数の生成でmodulo biasが生じることを防止するために，棄却サンプリング法を用いる．

参考：

![modulo bias 1](https://irreal.org/blog/?p=10812)

![modulo bias 2](https://cpprefjp.github.io/reference/random.html)

#### 棄却サンプリング法(Rejection Sampling)

確率分布から観測点を生成する基礎的な方法の1つ．
簡単に言えば，一定の範囲内に収まらない値が生成されたときは棄却，範囲内に収まる値が生成されたら受容するという考え方に基づいている．
一般的な説明としては，複雑な確率分布p(x)からのサンプリングが困難な場合に，サンプリング可能な別の確率分布q(x)(正規分布などよく知られたもの)を用いてサンプリングをする．このサンプリングした値を利用して，目的の確率分布に従うように(候補点となるサンプリングに対して)受容/棄却を繰り返し，最終的に目的の確率分布p(x)の標本を取得する方法である．

zimovkaで特定の範囲内[min, max]の乱数がほしいとき，modulo biasを取り除く方法として採用した．

おおまかなフロー：

1. uint32_t型の乱数を取得する
2. 取得した乱数をlimitと比較
   - limitはrangeの範囲内でとり得る乱数値の上界
3. 乱数値がlimitを超えたら棄却
4. 乱数値がlimitに収まれば受容

実装したソースは次の通り：

```cpp
/**
 * @brief 偏りを出さずに範囲内のランダムな整数値(uint32_t)を出す
 * 
 * サンプリングは棄却サンプリング法を使っている
 * 
 * @param min 
 * @param max 
 * @return std::uint32_t 
 */
std::uint32_t DeterministicRng::UniformU32(
    std::uint32_t min, std::uint32_t max
)
{
    // 引数の整合性チェック
    if(min > max){
        throw std::invalid_argument(
            "UniformU32 requires min <= max. "
        );
    }
    // 乱数のとり得る値の領域サイズ
    constexpr std::uint64_t DOMAIN_SIZE = std::uint64_t{1} << 32;
    // 乱数がとり得る値の範囲，要素数(0〜10なら，集合の要素数は11)
    const std::uint64_t range = static_cast<std::uint64_t>(max)
        - static_cast<std::uint64_t>(min) 
        + 1u;
    // rangeの範囲に一様に落とすために，棄却する上端の境界値の設定
    const std::uint64_t limit = DOMAIN_SIZE - (DOMAIN_SIZE % range);
    // 乱数の値
    std::uint32_t value = 0;
    // 棄却サンプリング法(limitを超えた場合は再度サンプリング)
    do{
        value = NextU32();
    } while (
        static_cast<std::uint64_t>(value) >= limit
    );
    // max/minの範囲内へ収めるオフセット
    const std::uint64_t offset = static_cast<std::uint64_t>(value) % range;
    
    return static_cast<uint32_t>(
        static_cast<std::uint64_t>(min) + offset
    );
}
```

ここで，DOMAIN_SIZEは$2^32$である．rangeは乱数を収めたい範囲であり，\[min, max\]の集合の要素数である．乱数はこのrange内に収める．
このとき，DOMAIN_SIZEをrangeで割るとmodulo biasが生じる．正確には，$DOMAIN\_SIZE \% range \neq 0$であれば，剰余に対応する乱数値が偏ってしまう．

つまり，

- $DOMAIN\_SIZE \% range$は「剰余」
- $DOMAIN\_SIZE - DOMAIN\_SIZE \% range$は「rangeの整数倍かつDOMAIN_SIZEを超えない最大値」
- limitは「rangeに対して，ちょうど同じ個数の剰余が出現する上限」
- $rand > limit$を超えると，「rangeの剰余が均等に出なくなるはみ出し」が含まれてしまう

limit以下，という制限を設けることで，modulo biasの原因である剰余の出現数の偏りを排除する．

#### float型の乱数

IEEE 754の浮動小数点算術の標準規格に準じ，24bitのfloatを使用する．
浮動小数点の乱数は，連続値を離散値で表現する都合上，\[0, 1\)によるスケーリングで偏りが生じやすい．
また，0は出てもよいが，1は出てはいけない．つまり1以下(サブノーマル)を許容すると，「1)」を前提としたシステムではまれに生じる再現性のない不具合につながる可能性があるためである．

再現性にも留意する必要がある．浮動小数点は丸めや実装差異によって，同一のシード値でも異なる結果が生じる可能性があるらしい．
そのため，zimovkaでは，整数ビットによる乱数生成→ビット操作による浮動小数点変換にすることで対応する．

```cpp
/**
 * @brief [0, 1)のfloat乱数値の生成
 * 
 * @return float 
 */
float DeterministicRng::UnitFloat() noexcept{
    // float型を[0, 1)の範囲に収める
    constexpr float SCALE = 1.0f / 16'777'216.0f;   // 1 / 2^64
    // 8桁右シフトして切り捨てた値をSCALEで[0, 1)に収める
    return static_cast<float>(
        NextU32() >> 8  // floatは仮数部23bitであり，2^24以上は表現できないので切り捨て
    ) * SCALE;
}

/**
 * @brief 偏りを出さずに引数の範囲内のfloat型乱数値へ変換する
 * 
 * @param min 
 * @param max 
 * @return float 
 */
float DeterministicRng::UniformFloat(float min, float max){
    // 引数の整合性チェック
    if(!std::isfinite(min)
    || !std::isfinite(max)
    || min > max)
    {
        throw std::invalid_argument(
            "UniformFloat received invalid range. "
        );
    }
    // max/min範囲内に収めつつfloat型の乱数を作る
    return min + (max - min) * UnitFloat();
}
```

#### ffast-mathオプションについて

zimovkaでは，ゲームプレイに関わる乱数，つまりリプレイで再現する必要がある乱数については，`-ffast-math`オプションを使用しない．

`-ffast-math`オプションは，有効にした場合，IEEE 754て定められた厳密な規則などの制限を緩め，最適化を積極的に行う．これによってプログラムを高速化できるが，代償として数値の再現性や正確性が損なわれる可能性がある．

例としては丸めや結合の考慮が緩み，演算の順序や計算での中間結果を保持しなくなったりする．更には-0.0/+0.0の区別を無視したりするらしい．

利用する場合は，あくまでもゲームプレイに関わらない演出部分の留め，ゲームプレイに`-ffast-math`オプションを侵食させないことが重要である．

#### 乱数のルール

- 乱数を進めるのは固定Update内だけ
- Renderでは乱数を使わない
- Debug表示で乱数を使わない
- SEやパーティクル用乱数とゲーム用乱数を混ぜない

将来的な構想：

```text
Gameplay RNG
  敵出現
  弾幕パターン
  アイテムドロップ

Cosmetic RNG
  粒子
  画面演出
  見た目だけの揺らぎ
```

乱数のアルゴリズム変更は，これまでのリプレイが使用できなくなる可能性が高い．そのため，RunRecordのバージョンを上げて区別すること．

### 2026/08/09

#### Game-like複合テストの実装

実際のゲームプレイに近い状態のテストGame-likeテストを実装し，ゲーム全体のシステム同士の連携がうまく行っているのかを確認する．大まかなコンセプトとして次のものを考えた：

1. UpdatePipelineにphase0_scenario_のようなメンバとクラス(Phase0ScenarioSystem)を用意して専用のテスト用関数で各種の処理を呼び出す
2. UpdatePipelineの中身を汚染しないように実装
3. phase0_scenario_では実際に乱数を消費
4. スクリプトを用意してスクリプトを読み込んでテストを実施
5. 乱数の性質上消費位置は必ず固定
6. プレイ/リプレイを分けてプレイ→リプレイで結果を比較
7. 状態はフィールド単位でハッシュで保持して比較
8. 処理時間なども保持して比較するが，保持時間はgtestでは比較せず，記録して比較

結果として作成したのが`test_phase0_gamelike_integration.cpp`である．

基本的な流れとしては次の通り：

1. プレイフェーズ
   - UpdatePipeline/Recorderを起動
   - phase0_script分UpdatePipelineを回して記録
   - 1ループ終了後，スナップショットを取得して次へ
     - 各システムの状態は累積ハッシュ値で記録※リプレイとの比較に用いる
2. リプレイフェーズ
   - RunPlayBackから記録した入力を読み込む
   - 入力値をUpdatePipelineへ流す
   - スナップショットを記録
     - 各システムの状態は累積ハッシュ値で記録※プレイとの比較に用いる
3. 比較フェーズ
   - 次の要素を比較
     - Tick数
     - ハッシュ値

#### ハッシュ値について

ハッシュ値の計算には次のヘルパ関数を定義している：

```cpp
/**
 * @brief 32ビット値をFNV-1a風に混合する
 * 
 * ※FNV-1a: 乗算と排他的論理和(XOR)のみを使用する非常にシンプルで高速な非暗号化ハッシュ関数
 * 
 * @param h: 累積ハッシュ値 
 * @param v: 混ぜ込みたい32ビット値
 * @return std::size_t 
 */
static std::size_t HashMix(std::size_t h, std::uint32_t v) noexcept{
    h ^= static_cast<std::size_t>(v);
    h *= 0x9e3779b97f4a7c15ULL; // bitsの拡散を助ける黄金比の小数部分の2乗(0.6180...^2)のマジックナンバー
    return h;
}

/**
 * @brief floatをbit-castしてHashMixに渡す
 * 
 * @param h: 累積ハッシュ値
 * @param f: float値※memcpyでビットをコピーするのでビットの暗黙的な変換は発生しない 
 * @return * std::size_t 
 */
static std::size_t HashMixFloat(std::size_t h, float f) noexcept{
    std::uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(bits));   // fのメモリ上のビット表現をそのままbitsへ渡す
    return HashMix(h, bits);
}
```

FNV-1a(Fowler–Noll–Vo, FNV)とは非暗号学的ハッシュ関数で，乗算と論理和(XOR)を用いるので非常に簡単に実装できる特徴がある．なお，FNV-1とFNV-1aなどバージョンがある．違いとしては乗算とXORを実行する順序が異なることである．

ヘルパ関数であるHashMixはこのFNV-1aに基づいて実装しており，ハッシュ値hにuint32_t型のデータ(ここでは入力ビット列)を与え，混ぜ込む関数である．
hとvでXORを取りハッシュ値にビット列を混ぜ込む．さらに定数`0x9e3779b97f4a7c15ULL`を乗算することでビット列を撹拌させている．これによって，ビット列の乗算の結果に非線形性を与えている．

HashMixFloat関数はfloatの値を安全にハッシュ値に混ぜ込むための関数である．float値は浮動小数点数であり，32ビットのデータは小数部分を含む数値を正確に表現するために使用される．この値をuint32_tで読み取ろうとすると未定義動作になる．memcpyはc++の標準で定められたビットコピーの動作であり，異なる型同士のビットのコピーを安全に実施できる．また，コンパイラがmovなどのコピー命令に置き換えるので，最適化に寄与する......らしい．エンディアンなどCPUのアーキテクチャに起因する差異は発生する可能性はあるらしいが，原則安全なコピー方法であるため，HashMixFloat→HashMixの順序でハッシュ値に混ぜ込んでいる．

#### 定数`0x9e3779b97f4a7c15ULL`

黄金比に由来する定数であり，64ビットの乱数生成器やハッシュ関数などで用いられるマジックナンバーである．データをうまく分散させるために使われる．FNV-1などでは初期値として定義されている．

この値自体は$2^{64}$を黄金比の値をスケールした無理数に近い定数であり，ビットの偏りが少なく「衝突」を防ぎやすい．黄金比は数字を効率的に均等に分散させられる性質があるようで，3距離定理などと呼ばれるようである．有理数ではなく無理数で分割することで同じパターンの繰り返しを回避しつつ，ある程度均等に分割することができ，その走査に**黄金比の小数部分**が有効のようである．

つまりこの定数を用いて，64ビットの整数空間を均等に分割しているということである．数式にするならこんな感じになる：

$V = \frac{2^{64}}{\phi} = 2^{64} \times (\sqrt{5} - 1)/2$

### 2026/08/12

#### テスト用スクリプト

ゲームプレイをなるべく再現するために，テスト用cppファイルにスクリプトを定義した．
シナリオとして，ステップごとに入力を変えていくために`ScenarioStep`を定義した．
例えばステップ0は「右へ移動+射撃」という操作をするスクリプトである．それに対して，`ScenarioStep`はそのステップを続けるTick数，どのキーを押すか，射撃するか，という情報を保持する．

```cpp
// ── シナリオスクリプト定義 ─────────────────────────────────
/**
 * @brief シナリオの1ステップ
 *
 * duration_ticks: このステップが継続するTick数
 * held_bits     : 押し続けるキー(移動方向など)
 * want_shoot    : このstepでShoot入力を生成するか(12tick間隔で射撃する想定)
 */
struct ScenarioStep{
    std::uint32_t duration_ticks;
    std::uint32_t held_bits;
    bool          want_shoot;
};

/**
 * @brief Phase0 シナリオスクリプト (合計360tick = 6秒)
 *
 * PlayerWeaponConfig デフォルト値:
 *   max_ammo=6, shot_cooldown_ticks=8, reload_duration_ticks=90
 *
 * 各ステップをインデックスで与え移動・射撃の組み合わせを網羅し，
 * 衝突/撃破/リロード/再発射が1シナリオに含まれるようにしている
 */
static constexpr std::array<ScenarioStep, 6> phase0_script = {{
    // ステップ0: 右移動 + 射撃(60tick)
    //     初弾が20tick前後で敵に命中, 6発打ち切り後にリロード開始
    {60u, ActionBit(zimovka::Action::MoveRight), true },
    // ステップ1: 左移動 + 射撃(60tick)
    //     リロード継続(90tick), 完了後に弾が再補充されて発射再開
    {60u, ActionBit(zimovka::Action::MoveLeft),  true },
    // ステップ2: 静止 + 射撃 (60tick)
    {60u, 0u,                                    true },
    // ステップ3: 右移動 + 低速(60tick, 射撃なし)
    //     Shoftで低速移動, Shootなし → 弾数変化なし
    {60u, ActionBit(zimovka::Action::MoveRight)
        | ActionBit(zimovka::Action::Slow),      false},
    // ステップ4: 左移動 + 射撃 (60tick)
    {60u, ActionBit(zimovka::Action::MoveLeft),  true },
    // ステップ5: 静止(60 tick, 射撃なし)
    {60u, 0u,                                    false},
}};
```

#### シナリオからの入力取得

シナリオからの入力取り出しは`GenerateNextInput()`を使用する．内部的に進めた`current_step_`を基にスクリプトから対応するステップの入力を取り出す．12TickごとにShoot入力をする，押された入力の保持や状態を確認している．なお，このときの入力は全てheldである

- pressed：今Tick押されている(helt) AND 前Tickで押されていない→このTickで押された
- held：スクリプトから受け取る
- released：前Tickで押された AND 今Tick押されていない

```cpp
/**
 * @brief 1Tick分のInputStateを生成し内部Tickを進める
 *
 */
[[nodiscard]]
InputState GenerateNextInput(){
    // 実施するスクリプト
    const ScenarioStep& step = phase0_script[current_step_];
    // 入力を作成
    // 押し続ける入力を保持
    std::uint32_t held = step.held_bits;

    // 12Tickごとに1TickだけShootを入力(武器システムはIsPressed=just-pressed入力で発射)
    if(step.want_shoot && tick_in_step_ % 12u == 0u){
        held |= ActionBit(zimovka::Action::Shoot);
    }

    // 今のTickで押された & 前回押されていない(前回押されたの否定) = pressed
    const std::uint32_t pressed = held & ~previous_held_;

    // 前回のTickで押された & 今回押されていない(今回押されているの否定) = released
    const std::uint32_t released = previous_held_ & ~held;

    previous_held_ = held;

    // 内部Tickを進める(スクリプトで定義した間隔を経過するまで，スクリプトのステップはそのまま)
    if(++tick_in_step_ >= step.duration_ticks){
        ++current_step_;
        tick_in_step_ = 0;
    }

    return InputState::FromBits(held, pressed, released);
}
```

#### release専用のテスト

releaseは`phase0_script`ステップ変化時に発生するのみで，ゲームプレイに絡んでこない．そのため，別途テストを設けた：

```cpp
/**
 * @brief released_bitsがラウンドトリップで保全されることを手動入力で検証
 *
 * Phase0InputScriptではreleasedの発生タイミングが不明瞭なため，
 * 確実にpress → releaseが起きる手動シーケンスで専用検証する.
 *
 * 入力シーケンス:
 *   tick0: MoveRight pressed  (held=R,      pressed=R,    released=0)
 *   tick1: MoveLeft  pressed, MoveRight released
 *                             (held=L,      pressed=L,    released=R)
 *   tick2: 全リリース         (held=0,      pressed=0,    released=L)
 *
 * releasedが実際に非ゼロであることを記録前にASSERTしてから
 * RunRecorder→RunPlaybackのラウンドトリップで完全一致を確認する.
 */
TEST(GameLikePhase0Test, RecordedInput_ReleasedBits_RoundTrip){
    const std::uint32_t R = ActionBit(zimovka::Action::MoveRight);
    const std::uint32_t L = ActionBit(zimovka::Action::MoveLeft);
    // リリースが発生する入力
    const std::array<InputState, 3> hand_inputs = {{
        InputState::FromBits(R, R, 0u),     // tick0: press R
        InputState::FromBits(L, L, R),      // tick1: press L / release R
        InputState::FromBits(0u, 0u, L),    // tick2: release L
    }};

    // releasedが本当に非ゼロか事前確認(テストの前提条件の保証)
    ASSERT_EQ(hand_inputs[0].GetReleasedBits(), 0u) << "tick0: released=0 想定";
    ASSERT_EQ(hand_inputs[1].GetReleasedBits(), R)  << "tick1: MoveRight released 想定";
    ASSERT_EQ(hand_inputs[2].GetReleasedBits(), L)  << "tick2: MoveLeft  released 想定";

    // R押下→R離す，L押下→L離すを記録
    RunRecorder recorder;
    recorder.Start(0u);
    for(const auto& inp : hand_inputs){
        recorder.Record(inp);
    }
    recorder.Stop();

    // 上記入力の記録を再現して検証
    RunPlayback playback;
    ASSERT_EQ(playback.Start(recorder.GetRecord()), PlaybackStartResult::Started);
    // 上記の入力vector分ループ
    for(std::size_t t = 0; t < hand_inputs.size(); ++t){
        const auto opt = playback.ConsumeNextInput();
        ASSERT_TRUE(opt.has_value()) << "t=" << t;
        EXPECT_EQ(opt->GetHeldBits(),     hand_inputs[t].GetHeldBits())
            << "held_bits 不一致 t=" << t;
        EXPECT_EQ(opt->GetPressedBits(),  hand_inputs[t].GetPressedBits())
            << "pressed_bits 不一致 t=" << t;
        EXPECT_EQ(opt->GetReleasedBits(), hand_inputs[t].GetReleasedBits())
            << "released_bits 不一致 t=" << t;
    }
    EXPECT_TRUE(playback.IsFinished());
}
```

### 2026/08/15

#### 偽陰性の排除

ゲームプレイの再現をするため，敵を撃破した/していないであったり，弾を撃った/撃っていないなどの状況が発生する．このとき，例えば弾を発射していないから敵を撃破していないのか，弾を撃って敵に当たらなかった(撃破できなかった)のかわからないこと気づいた．

→累積値を用いて全体の結果を検証する方針にした

```cpp
/**
 * @brief シナリオ終了後に比較するための累積値
 * 
 * 両方ゼロ(Play/Replay)の場合で正常と誤判定されないように累積値を用いる
 */
struct GameLikeTotals{
    std::uint32_t shots_fired = 0;
    std::uint32_t reload_started = 0;
    std::uint32_t reload_completed = 0;

    std::uint32_t enemy_hits = 0;
    std::uint32_t enemy_kills = 0;

    std::uint32_t player_hits = 0;
};
```

#### ソークテストの導入

累積的なズレによるエラーが無いかを確認するために，ソークテスト用のクラス`SoakScenarioSystem`を追加した．これは規定のTick回数なんどもゲームプレイライクなテストを繰り返す．
3600Tickで60秒相当の処理を実施する．また，スクリプトは使いまわすため，
`phase0_script[current_step_ % phase0_script.size()];`で剰余を利用して3600Tick間まわすようにした．それ以外は基本的にゲームプレイ用のクラス`Phase0InputScript`と同じである．

#### RecordProperty

Google TestのAPIでRecordProperty()を導入した．これはテストのレポート生成で用いる．`--gtest_output=xml`というオプションをテスト実行時にコマンドラインで指定すると出る．
ただ最終的にはcsvで処理時間の計測結果を出すことにした．

#### 乱数の分離

ゲームプレイテストの実施当初は入力は乱数を用いて，テストのたびに乱数によって結果が変わるようにしていたが，`Phase0InputScript`から乱数を排除した．

### 2026/08/20

#### 「異なるseedでゲーム状態が変わること」を確認するテスト

RNGのシード値をhashに直接含めるとseed差異だけで即座にhashが変わることに気づいていなかった．常に成功するテスト担っていたので，解決策として include_rngフラグで2種類のhashを計算することにした：

- state_hash（RNG含む）→ Play/Replayの決定論性確認用
- world_hash（RNG除外）→ 異なるseedのゲームワールド状態比較用

#### ベンチマーク計測

ベンチマーク計測用に，TimingStats.cppとCSV出力を実装した．性能判断用のベンチマークとして，平均値/p95/p99/最大値を計測する．

p95/p99とは，性能試験などでよく登場する指標でレイテンシ指標である．pXXの数字はパーセンタイルであり，p99がソートされた数字のうち，99%がこの値以内に収まるということである．例えばATMでの待機時間でp99が3分であれば，99%の人は3分以内の待機時間でATMを利用することができるということである．逆に言えば，1%の人間は3分以上待った，といえる．

この統計値はTimingStats構造体で定義した．なお，ソートされていないと95%, 99%の場所が割り出せないことに留意する．

```cpp
struct TimingStats{
    std::int64_t count  = 0;
    std::int64_t avg_ns = 0;
    std::int64_t p95_ns = 0;
    std::int64_t p99_ns = 0;
    std::int64_t max_ns = 0;

    /**
     * @brief サンプル列(ns単位)から統計を計算する
     *
     * samplesはコピーして内部でsortするため，呼び出し元の順序は保持される
     *
     * @param samples 処理時間サンプル列(ns)
     * @return TimingStats
     */
    static TimingStats Compute(std::vector<std::int64_t> samples){
        // 引数チェック
        if(samples.empty()){
            return {};
        }
        // サンプル群をソート
        std::sort(samples.begin(), samples.end());
        
        TimingStats s;
        s.count = static_cast<std::int64_t>(samples.size());
        // 計算(sum, avg)
        // [first, last)で畳み込み(デフォルトは加算+なので合計値が求まる), 初期値ゼロ
        const std::int64_t sum = std::accumulate(
            samples.begin(), samples.end(), std::int64_t{0}
        );
        s.avg_ns = sum / s.count;
        
        // パーセンタイル関数(samplesはソート済みである必要がある)
        auto pct = [&](double p) -> std::int64_t {
            // サンプリング用インデックスの計算
            const std::size_t idx = static_cast<std::size_t>(
                // (size - 1)が最大インデックス，size_tなので0.5を加算して四捨五入する
                p / 100.0 * static_cast<double>(samples.size() - 1) + 0.5
            );
            // idxが範囲外にならないようにclampして確率pの位置にあるサンプルを返す
            return samples[std::min(idx, samples.size() - 1u)];
        };
        s.p95_ns = pct(95.0);
        s.p99_ns = pct(99.0);
        s.max_ns = samples.back();  // ソート済みなので最大値

        return s;
    }
};
```

CSV出力：

`zimovka/bench_results/` に吐き出すようにしており，C++20環境なので`filesytem`を使用する．

```cpp
/**
 * @brief タイミングの統計値をCSVファイルに追記する
 *
 * プロセス内で最初に呼ばれたときはファイルを新規作成してヘッダ行を書き込み，
 * 以降の呼び出しは同じファイルに追記する．
 * ディレクトリが存在しない場合は自動で作成する．
 *
 * p95, p99は上位X%の値→遅い処理のみなす境界値
 * 
 * CSV列: suite,test,count,avg_us,p95_us,p99_us,max_us
 *        テストスイート，テスト名，Tick数，p95の値，p99の値，最大値
 * 
 * @param path      出力ファイルパス (例: "bench_results/timing.csv")
 * @param suite     テストスイート名
 * @param test_name テスト(またはサブ項目)の名前
 * @param s         書き込む統計値
 */
inline void AppendTimingCSV(
    const std::string& path,
    const std::string& suite,
    const std::string& test_name,
    const TimingStats& s
){
    namespace fs = std::filesystem;

    // 初回呼び出し時はtrunc(上書き)でヘッダ行を書き，以降はappend
    static bool header_written = false;
    // 親ディレクトリbench_resultsの存在チェック
    const auto parent = fs::path(path).parent_path();
    if(!parent.empty()){
        fs::create_directories(parent);
    }
    // trunc/appendの切り替え
    // 書き込み用openフラグoutとモード(trunc/app)をビット演算で指定する
    const auto mode = header_written
        ? (std::ios::out | std::ios::app)       
        : (std::ios::out | std::ios::trunc);

    std::ofstream f(path, mode);
    // ファイルオープンに失敗したら何もしない
    if(!f){
        return;
    }

    if(!header_written){
        f << "suite,test,count,avg_us,p95_us,p99_us,max_us\n";
        header_written = true;
    }
    f << suite     << ','
      << test_name << ','
      << s.count   << ','
      << s.avg_ns / 1000 << ','
      << s.p95_ns / 1000 << ','
      << s.p99_ns / 1000 << ','
      << s.max_ns / 1000 << '\n';
}
```

#### ベンチマークの結果

CSVのデータは次の通り：

```csv
suite,test,count,avg_us,p55_us,p99_us,max_us
SteadyTest,ActiveCountsAndStatsAreStableFor600Ticks,600,168,155,268,375
CollisionChurnTest,SpawnCollideRespawnIsStableFor1000Cycles,1000,3,3,3,8
GameLikePhase0Test,PlayAndReplayProduceSameStateHash/play,360,15,15,20,30
GameLikePhase0Test,PlayAndReplayProduceSameStateHash/replay,360,15,15,20,24
GameLikePhase0Test,SoakTest_3600Ticks,3600,15,15,20,41
```

全体として，フェーズゼロの実装地点では全体的な処理に余裕がある：

- SteadyTest：(1200敵弾+100自機弾+10敵 × 衝突2種)
  - avg≈108µs, p99≈224µs
- ChurnTest(10体spawn+衝突×1000cycle)
  - avg≈4µs, p99≈5µs, max≈15µs
- Game-like 1tick(ゲームロジック全体)
  - avg≈6〜10µs, p99≈8〜23µs

**総評**：

60FPSの予算である16,667µs(16.67ms)に対して，最重テストでもp99が約1.3%であり，余裕である．
Release(-O2)のオプションをつけるため，5〜10倍程度の改善が見込まれる．
p99/avg ≈ 2倍以上はOSのスケジューリングジッタ(ばらつき)，
max/p99 ≈ 3倍以上はキャッシュウォームアップによるスパイクが主因と思われる．

### 2026/08/23

#### Valgrindの実行

phase 0クローズのためValgrindを実行した．実行結果は次の通り：

```text
==84675== 6,956 (232 direct, 6,724 indirect) bytes in 1 blocks are definitely lost in loss record 3,025 of 3,030
==84675==    at 0x484D953: calloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==84675==    by 0x5F9C232: ??? (in /usr/lib/x86_64-linux-gnu/libdbus-1.so.3.32.4)
==84675==    by 0x5FA4587: ??? (in /usr/lib/x86_64-linux-gnu/libdbus-1.so.3.32.4)
==84675==    by 0x5FA689D: ??? (in /usr/lib/x86_64-linux-gnu/libdbus-1.so.3.32.4)
==84675==    by 0x5F96872: ??? (in /usr/lib/x86_64-linux-gnu/libdbus-1.so.3.32.4)
==84675==    by 0x5F8228D: ??? (in /usr/lib/x86_64-linux-gnu/libdbus-1.so.3.32.4)
==84675==    by 0x5F836F0: ??? (in /usr/lib/x86_64-linux-gnu/libdbus-1.so.3.32.4)
==84675==    by 0x4A1E9D2: SDL_DBus_Init_Spinlocked (SDL_dbus.c:153)
==84675==    by 0x4A1E9D2: SDL_DBus_Init (SDL_dbus.c:175)
==84675==    by 0x48A3001: SDL_InitSubSystem_REAL.part.0 (SDL.c:225)
==84675==    by 0x11181A: zimovka::SdlContext::Core::Core() (SdlContext.cpp:18)
==84675==    by 0x110066: zimovka::SdlContext::SdlContext() (SdlContext.hpp:50)
==84675==    by 0x10EE39: zimovka::Application::Run(int, char**) (Application.cpp:30)
```

簡単な流れとしては，calloc→libdbus-1.so→SDL_DBus_Initと続く．

> ==84675== LEAK SUMMARY:
> ==84675==    definitely lost: 232 bytes in 1 blocks
> ==84675==    indirectly lost: 6,724 bytes in 44 blocks

とあるように，完全にcleanではないがこれは前作のTheMysteriousForestでも発生した事象であり，SDL起因のメモリリークである．

Linux版SDL2はウィンドウシステム統合のためにD-Bus接続を初期化し，D-Bus/glibはこのオブジェクトをプロセス終了まで保持するシングルトンとして扱うため，SDL終了時までD-Busが生存しメモリリークとなる．

zimovkaで取り逃がしたメモリではないため，プロジェクトコード起因のリークではないとする．

### 2026/08/26

#### CMakeListsの整理

現状のCMakeLists.txtは3箇所存在する→root/tests/integration_tests．
フェーズ0の段階ではまだ問題ないが，今後TextureやAudioなどの要素が増えると管理や同期がどんどん煩雑になる．

そのためcppファイルを各所に記述しなくて良いように，原則rootのCMakeLists.txtをまとめて変数化し，それをテスト用のCMakeLists.txtへ適用する．

root/CMakeLists.txt：

```cmake
add_executable(${PROJECT_NAME}
    src/main.cpp
    src/app/Application.cpp
    src/core/DeterministicRng.cpp
    src/platform/SdlContext.cpp
    src/platform/Window.cpp
    src/rendering/Renderer.cpp
    src/rendering/PrimitiveRenderer.cpp
    src/rendering/TextTexture.cpp
    src/input/InputState.cpp
    src/input/InputSystem.cpp
    src/systems/player/PlayerSystem.cpp
    src/systems/player/PlayerWeaponSystem.cpp
    src/systems/bullet/BulletSystem.cpp
    src/systems/collision/CollisionSystem.cpp
    src/systems/enemy/EnemySystem.cpp
    src/engine/update/UpdatePipeline.cpp
    src/debug/DebugOverlay.cpp
    src/replay/RunRecorder.cpp
)
```

これまでは`add_executable(${PROJECT_NAME}...`にソースファイルを列記していたが，それを修正してソースごとに変数化している．具体的には次の通り：

- ZIMOVKA_CORE_SOURCES
  - ゲームシステムの本体部分
  - SDLに直接依存しないシステムが該当する
- ZIMOVKA_ENGINE_SOURCES
  - ゲームのエンジン部分
  - ゲーム実行に関係する処理を行うファイルを記述する
- ZIMOVKA_APP_SOURCES
  - ゲームシステムと密接に結びつくロジック部分
  - SDLの呼び出しなど密接に依存しているソースも対象

```cmake
# ──────────────────────────────────────────────────────
# ソースファイルの分類
# ──────────────────────────────────────────────────────

# ── ゲームシステム本体(CORE) ──────────────────────────
# SDL不要・テスト可能なゲームシステム群
# 新しいシステムクラスを追加したらここに1行追記するだけでOK
# unit tests/integration tests/zimovka本体のそれぞれに適用される
set(ZIMOVKA_CORE_SOURCES
    ${CMAKE_SOURCE_DIR}/src/core/DeterministicRng.cpp
    ${CMAKE_SOURCE_DIR}/src/input/InputState.cpp
    ${CMAKE_SOURCE_DIR}/src/rendering/PrimitiveRenderer.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/bullet/BulletSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/player/PlayerSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/player/PlayerWeaponSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/enemy/EnemySystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/collision/CollisionSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/replay/RunRecorder.cpp
)

# ── エンジン層(ENGINE) ────────────────────────────────
# UpdatePipeline + リプレイ系
# unit testでは不要/複合試験・本体で使用する
set(ZIMOVKA_ENGINE_SOURCES
    ${CMAKE_SOURCE_DIR}/src/engine/update/UpdatePipeline.cpp
)

# ── 本体専用ソース(SDL依存・テスト対象外) ──────────────
# InputSystem(SDL events), Platform/Rendering/App/Debug層
# 原則zimovka本体で使う
set(ZIMOVKA_APP_SOURCES
    src/input/InputSystem.cpp
    src/platform/SdlContext.cpp
    src/platform/Window.cpp
    src/rendering/Renderer.cpp
    src/rendering/TextTexture.cpp
    src/app/Application.cpp
    src/debug/DebugOverlay.cpp
)

# ── 本体ビルド ────────────────────────────────────────
add_executable(${PROJECT_NAME}
    src/main.cpp
    ${ZIMOVKA_CORE_SOURCES}
    ${ZIMOVKA_ENGINE_SOURCES}
    ${ZIMOVKA_APP_SOURCES}
)
```

この定義した変数は，各テスト用のCMakeLists.txtへ記述する．

tests/CMakeLists.txt

```cmake
# ビルドする実行ファイル設定
add_executable(zimovka_tests
    test_Vec2.cpp
    test_InputState.cpp
    test_InputSystem.cpp
    test_BulletSystem.cpp
    test_EnemySystem.cpp
    test_PlayerSystem.cpp
    test_Collision.cpp
    test_DebugAccumulator.cpp
    test_RunRecorder.cpp
    test_PlayerWeaponSystem.cpp
    test_DeterministicRng.cpp
    ${ZIMOVKA_CORE_SOURCES}
    ${CMAKE_SOURCE_DIR}/src/input/InputSystem.cpp
)
```

integration_tests/CMakeLists.txt

```cmake
# 複合試験ソースの指定
add_executable(zimovka_integration_tests
    test_phase0_steady_integration.cpp
    test_phase0_churn_integration.cpp
    test_phase0_gamelike_integration.cpp
    ${ZIMOVKA_CORE_SOURCES}
    ${ZIMOVKA_ENGINE_SOURCES}
    ${CMAKE_SOURCE_DIR}/src/replay/RunPlayback.cpp
)
```

### 2026/08/29

#### PatternSystemの作成

Phase1の取っ掛かりとして，5way弾を発射させる．そのために，弾の広がり(Emit)などを処理するPatternSystemを作成した．EnemyはPatternSystemを持たないが，PatternSystemはEnemyが持っている発射のクールダウンなどの変数を参照する．

PatternEmitRequestは現状は扇状に広がる5way弾の定義を起点に定義している．これはパターンの定義ではなく，この設定で弾を発射させる要求(request)に近い．そのため，requestという語を含めている．

PatternEmitRequest.hpp

```cpp
#ifndef ZIMOVKA_SYSTEMS_PATTERN_PATTERNEMITREQUEST_HPP_
#define ZIMOVKA_SYSTEMS_PATTERN_PATTERNEMITREQUEST_HPP_

#include <cstdint>

#include "zimovka/core/Vec2.hpp"

namespace zimovka{
/**
 * @brief 発射要求する弾の各種項目の定義
 * 
 */
struct PatternEmitRequest{
    Vec2 origin{};                      // 原点座標
    float base_angle_rad        = 0.0f; // 基準の傾き
    std::uint32_t bullet_count = 0;     // パターンが持つ弾数
    // 弾のパラメータ
    float spread_rad    = 0.50f;
    float bullet_speed  = 180.0f;
    float bullet_radius = 3.0f;
};
}   // namespace zimovka

#endif  // ZIMOVKA_SYSTEMS_PATTERN_PATTERNEMITREQUEST_HPP_

```

PatternSystem.hpp

```cpp

#ifndef ZIMOVKA_SYSTEMS_PATTERN_PATTERNSYSTEM_HPP_
#define ZIMOVKA_SYSTEMS_PATTERN_PATTERNSYSTEM_HPP_

#include <cstddef>

#include "zimovka/core/Vec2.hpp"
#include "zimovka/systems/bullet/BulletSystem.hpp"
#include "zimovka/systems/pattern/PatternEmitRequest.hpp"

namespace zimovka{
/**
 * @brief 指定されたパターンで弾を生成するシステム
 * 
 */
class PatternSystem{
public:
    std::size_t EmitSpread(
        const PatternEmitRequest& pattern, 
        BulletSystem& bullets
    );
};
}   // namespace zimovka

#endif  // ZIMOVKA_SYSTEMS_PATTERN_PATTERNSYSTEM_HPP_

```

#### Enemyとの接続

PatternSystemとEnemyを接続して，敵から弾が発射されるようにする必要がある．そのため，Enemyに管理用の変数を追加する．ただし，EnemySystem内でPatternSystemを保持しない．Spawnなどで変数へ代入するくらいである：

Enemy.hpp

```cpp
#ifndef ZIMOVKA_SYSTEMS_ENEMY_ENEMY_HPP_
#define ZIMOVKA_SYSTEMS_ENEMY_ENEMY_HPP_

#include <cstdint>

#include "zimovka/core/Circle.hpp"
#include "zimovka/core/Vec2.hpp"

namespace zimovka{
/**
 * @brief 敵のデータ構造(コンポーネント)
 * 
 * 当たり判定(hurtbox)は円で管理し，大型の敵は円の組み合わせで表現する
 */
struct Enemy{
    // 活性/非活性で管理
    bool active = false;
    // ゲーム上の中心座標/速度
    Vec2 position{0, 0};
    Vec2 velocity{0, 0};
    // 描画用サイズ(描画時のみ左上座標で管理する)
    Vec2 render_size{32.0f, 32.0f};

    // 自機弾を受けるhurtbox
    Vec2 hurtbox_offset{};
    float hurtbox_radius = 13.0f;

    // Playerとの接触判定用円
    Vec2 contact_offset{};
    float contact_radius = 10.0f;

    std::int32_t hp = 1;

    // 弾発射関係
    std::uint32_t fire_timer_ticks    = 0;  // カウントダウン
    std::uint32_t fire_interval_ticks = 120;// デフォルトは120Tick周期

    // 自機弾との当たり判定用円を返す
    Circle GetHurtboxCircle() const noexcept{
        return Circle{position + hurtbox_offset, hurtbox_radius};
    }
    // プレイヤーとの接触判定用円を返す
    Circle GetContactCircle() const noexcept{
        return Circle{position + contact_offset, contact_radius};
    }
};

}   // namespace zimovka

#endif  // ZIMOVKA_SYSTEMS_ENEMY_ENEMY_HPP_

```

実際に敵から発射させる処理は`UpdatePipeline::UpdateEnemy()`が担っている：

```cpp
/**
 * @brief 敵の更新
 * 
 * @param dt 
 */
void UpdatePipeline::UpdateEnemy(float dt){
    SpawnEnemyTest();
    enemy_system_.Update(dt, world_width_, world_height_);
    // 発射処理
    for(Enemy& e : enemy_system_.GetEnemies()){
        // 非活性は無視
        if(!e.active){
            continue;
        }
        // インターバル消費(デクリメント後に評価されることに注意)
        if(--e.fire_timer_ticks > 0){
            continue;
        }
        // パターン設定
        PatternEmitRequest pattern{};
        constexpr float pi = std::numbers::pi_v<float>;
        pattern.origin = e.position;
        pattern.base_angle_rad = pi * 0.5f;
        pattern.bullet_count = 5;
        pattern.spread_rad = pi * 0.25f;
        // 発射
        (void)pattern_system_.EmitSpread(pattern, enemy_bullets_);
        // インターバル再設定
        e.fire_timer_ticks = e.fire_interval_ticks;
    }
}
```

なお，zimovkaは画面上に表示される弾の数の上限を現状は1200としているため，例えば5way弾を発射するときに画面上に弾が1197個存在していた場合，3way弾になってしまう．そのためチェックしなければならない：

PatternSystem::EmitSpread():

```cpp
/**
 * @brief 放射状に広がるパターン
 * 
 * @param pattern 
 * @param bullets 
 * @return std::size_t 
 */
std::size_t PatternSystem::EmitSpread(
    const PatternEmitRequest& pattern, 
    BulletSystem& bullets
)
{
    // 引数のパターンチェック
    if (!std::isfinite(pattern.origin.x)
     || !std::isfinite(pattern.origin.y)
     || !std::isfinite(pattern.base_angle_rad)
     || !std::isfinite(pattern.spread_rad)
     || !std::isfinite(pattern.bullet_speed)
     || !std::isfinite(pattern.bullet_radius)
     || pattern.bullet_count  == 0
     || pattern.spread_rad    < 0.0f
     || pattern.bullet_speed  <= 0.0f
     || pattern.bullet_radius <= 0.0f)
    {
        return 0;
    }
    // 上限値に対して発射可能か
    const std::size_t avaulable = bullets.GetCapacity() - bullets.CountActive();
    if(avaulable < pattern.bullet_count){
        return 0;
    }
    // 出現数
    std::size_t spawned = 0;
    // 開始地点の角度
    const float begin_angle = 
        pattern.base_angle_rad - pattern.spread_rad*0.5f;   // 90度を中心に対象的な5way
    // パターンの進行度合い
    const float step = pattern.bullet_count > 1 ? 
        pattern.spread_rad / static_cast<float>(pattern.bullet_count - 1) : 0.0f;
    // パターン開始
    for(std::uint32_t i = 0; i < pattern.bullet_count; ++i){
        // 拡散角度
        const float angle = begin_angle + step * static_cast<float>(i);
        // 速度
        const Vec2 velocity{
            std::cos(angle) * pattern.bullet_speed, // x軸
            std::sin(angle) * pattern.bullet_speed  // y軸
        };
        // 上記で設定した角度・速度で弾を出現
        if(bullets.Spawn(
            pattern.origin, velocity, pattern.bullet_radius
        ))
        {
            ++spawned;
        }
    }
    return spawned;
}
```

このパターンを用いると，敵が画面下へ5way弾を発射する．引数として渡されるbase_angleが`pattern.base_angle_rad = pi * 0.5f;`である．つまり$\frac{\pi}{2}$である．SDLは下方向がy軸の増加方向であるから，円に対して90度となるのは下向きであることに留意すること．この90度を起点に，spread_radをかけて角度をずらしている．

#### PatternSystem::EmitSpread()の抽象化について

EmitSpread()は引数で与えられた角度などのデータを基に，扇状に弾を発射する関数である．

上記で記述したUpdatePipeline::UpdateEnemy()での呼び出しは次のとおりである：

```cpp
// パターン設定
PatternEmitRequest pattern{};
constexpr float pi = std::numbers::pi_v<float>;
pattern.origin = e.position;
pattern.base_angle_rad = pi * 0.5f;
pattern.bullet_count = 5;
pattern.spread_rad = pi * 0.25f;
// 発射
(void)pattern_system_.EmitSpread(pattern, enemy_bullets_);
```

この`PatternEmitRequest`の設定は非自機狙い弾である．しかし次のように計算した角度を渡すと，自機狙い弾になる：

```cpp
// パターン設定
constexpr float pi = std::numbers::pi_v<float>;
PatternEmitRequest pattern{};
// 自機狙い弾設定
const Vec2 to_player = 
    player_system_.GetPlayerPosition() - e.position;
// 原点→対象の向きの角度を得る(atanでは象限を区別できない)
const float base_angle = std::atan2(to_player.y, to_player.x);
pattern.origin = e.position;
// pattern.base_angle_rad = pi * 0.5f;  // 非自機狙い
pattern.base_angle_rad = base_angle;    // 自機狙い
pattern.bullet_count = 5;
pattern.spread_rad = pi * 0.25f;
// 発射
(void)pattern_system_.EmitSpread(pattern, enemy_bullets_);
```

`atan2`は2つの引数(y, x)を受け取り，原点→対象に対する向きを計算する関数である．ここでの原点とは，敵→自機であることから敵である．to_playerというVec2は，Player - Enemyで求めており，敵→自機の2次元ベクトルである．

`atan`という関数もあるが，この関数は象限を区別できない．つまりatan(y/x)は(y, x) = (1, 1)であったら1，しかし(y, x) = (-1, -1)でも1となってしまう．実際には180度正反対であるため，引数の符号を見る`atan2`を使わなければならない．

なお，引数は第一引数がy，第二引数がxである．これはおそらくFORTRANのATAN2が起源であることに由来していると思われる．

自機狙い弾だけでなく，回転する5way弾もEmitSpreadに渡すbase_angle_radを調整すれば良い：

```cpp
pattern.base_angle_rad =
    std::numbers::pi_v<float> * 0.5f
    + enemy.fire_angle_offset_rad;  // Enemyが持っていると仮定する
```

と定めれば良い．APIとして，非自機狙い/自機狙い/回転と分離する必要はなく，扇状に弾を放つという部分を抽象化して実装している．

### 2026/09/01

#### ボムの実装

シューティングゲームおなじみのボムを実装した．
よくあるボムの特徴としては次のものが挙げられる：

- 画面の大部分へのダメージ
- 画面上の弾の打ち消し
- プレイヤーの無敵

zimovkaでもひとまずこちらの仕様をベースとして実装し，以降のフェーズで調整していく．また，ボムは入力後に数秒の無敵時間を持つため，被弾ギリギリで入力をする，あるいは被弾した瞬間に入力する「食らいボム」がある．

つまり被弾に対して，僅かな時間入力を受け付ける時間がある．これはコヨーテジャンプと同じように，システム上の判定に対してわずかに猶予を持たせるようにしている．
そのため，ボムに関係する状態(State)として次のものを管理する：

```cpp
#ifndef ZIMOVKA_SYSTEMS_BOMB_PLAYERBOMBSTATE_HPP_
#define ZIMOVKA_SYSTEMS_BOMB_PLAYERBOMBSTATE_HPP_

#include <cstdint>

namespace zimovka{
/**
 * @brief プレイヤーのボムに関する状態管理用構造体
 * 
 */
struct PlayerBombState{
    std::uint32_t stock = 3;
    std::uint32_t invincible_ticks_remaining = 0;       // ボム発動中の無敵
    std::uint32_t grace_ticks_remaining      = 0;       // 食らいボム受け付け時間
    bool          has_pending_hit            = false;   // 解決待ちの被弾

    // getter
    bool IsInvincible() const noexcept{
        return invincible_ticks_remaining;
    }
    bool HasPendingHit() const noexcept{
        return has_pending_hit;
    }
};

}   // namespace zimovka

#endif  // ZIMOVKA_SYSTEMS_BOMB_PLAYERBOMBSTATE_HPP_

```

#### UpdatePipelineへの接続

メインとなる`UpdateTick()`処理にボムの処理を導入した．これによって戻り値を伝搬させることで**実際の当たり判定処理をBombSystemへ移譲している**．

つまり，CollisionSystemによる当たり判定は，あくまでも当たった事実を検出するだけである．実際の被弾処理はBombSystemへ移譲し，「被弾を確定させるか」を決めている．

```cpp
/**
 * @brief ここで固定更新順序を実装する
 * 各サブシステムから伝搬されるイベントを受け取り上位へ伝搬させる
 * 
 * @param dt 
 * @param input 
 * @return * GameplayTickEvents 
 */
GameplayTickEvents UpdatePipeline::UpdateTick(float dt, const InputState& input){
    // イベント受け取り用
    GameplayTickEvents events{};
    // Simulation pipeline:
    // 1. Player movement
    // 2. Player weapon
    // 3. Enemy movement
    // 4. Enemy fire
    // 5. Projectile movement
    // 6. Collision
    // 7. State resolution
    // ── 実装・性能試験用 ───────────────────────────────────────
    SpawnPhase0EnemyIfNeeded();
    // ─────────────────────────────────────────
    UpdatePlayer(dt, input);
    events.weapon = UpdateWeapons(input);
    UpdateEnemy(dt);
    UpdateProjectiles(dt);
    bool raw_player_hit = false;
    // 被弾したかどうかのみを見る
    ResolveCollisions(raw_player_hit, events.enemy_hit);
    // ボム処理開始
    events.bomb = UpdateBomb(input, raw_player_hit);
    // 被弾確定時の後処理
    if(events.bomb.hit_applied){
        player_system_.Initialize(world_width_, world_height_);
        enemy_bullets_.Clear();
        player_bullets_.Clear();
        player_weapon_system_.Reset();
        events.player_hit = true;
    }

    // 最後に伝搬したイベントを返す
    ++tick_index_;
    return events;
}
```

### 2026/09/03

#### 非constなGetEnemyに戻す

PatternSystemとEnemySystemの接続において，Enemyが持っている発射管理用の変数をUpdatePipelineで減算する必要があった．そのため，非constなgetterを定義し直している．しかし当然ながら，なるべく非constな参照は抑えるべきである．

また，EnemySystemはEnemyのactive数を管理するactive_count_を持っており，外部に非constなgetterを公開していると，カウントの整合性が崩れる可能性がある．
そのため修正を行った．

```diff
/**
 * @brief 敵の更新
 * 
 * NOTE: 現状は発射タイマーを書き換えるためにEnemyを非constな参照をしているが，後々修正しないといけない
 * 
 * @param dt 
 */
void UpdatePipeline::UpdateEnemy(float dt){
    enemy_system_.Update(dt, world_width_, world_height_);
+    enemy_system_.UpdateFire(
+        pattern_system_,
+        enemy_bullets_,
+        player_system_.GetPlayerPosition()
+    );
-    // 発射処理
-    for(Enemy& e : enemy_system_.GetEnemies()){
-        // 非活性は無視
-        if(!e.active){
-            continue;
-        }
-        // インターバル消費→判定
-        // 1つのif文にまとめると==0のときに1回continueしてしまう
-        if (e.fire_timer_ticks > 0) {
-            --e.fire_timer_ticks;
-        }
-        if (e.fire_timer_ticks > 0) {
-            continue;
-        }
-        // パターン設定
-        constexpr float pi = std::numbers::pi_v<float>;
-        PatternEmitRequest pattern{};
-        // 自機狙い弾設定
-        const Vec2 to_player = 
-            player_system_.GetPlayerPosition() - e.position;
-        // 原点→対象の向きの角度を得る(atanでは象限を区別できない)
-        const float base_angle = std::atan2(to_player.y, to_player.x);
-        pattern.origin = e.position;
-        // pattern.base_angle_rad = pi * 0.5f;  // 非自機狙い
-        pattern.base_angle_rad = base_angle;    // 自機狙い
-        pattern.bullet_count = 5;
-        pattern.spread_rad = pi * 0.25f;
-        // 発射
-        (void)pattern_system_.EmitSpread(pattern, enemy_bullets_);
-        // インターバル再設定
-        e.fire_timer_ticks = e.fire_interval_ticks;
-    }
}
```

UpdatePipeline::UpdateEnemy()に書いていた更新処理をEnemySystem::EnemyFire()へ移管した：

```cpp
/**
 * @brief 発射タイマーを管理し，タイムアップした敵のパターン発射を行う
 * EnemySystemが内部でenemy.fire_timer_ticksを操作する
 *
 * @param pattern       パターンシステム
 * @param enemy_bullets 敵弾プール
 * @param player_pos    自機座標(自機狙い弾の角度計算に使用)
 */
void EnemySystem::UpdateFire(
    PatternSystem& pattern,
    BulletSystem& enemy_bullets,
    const Vec2& player_pos
){
    // PI
    constexpr float pi = std::numbers::pi_v<float>;
    for(auto& e : enemies_){
        if(!e.active){
            continue;
        }
        // インターバル消費→判定
        // 1つのif文にまとめると==0のときに1回continueしてしまうので二段にしている
        if(e.fire_timer_ticks > 0){
            --e.fire_timer_ticks;
        }
        if(e.fire_timer_ticks > 0){
            continue;
        }
        // 自機狙い角度の計算
        const Vec2 to_player = player_pos - e.position;
        const float base_angle = std::atan2(to_player.y, to_player.x);
        // パターン設定
        PatternEmitRequest req{};
        req.origin         = e.position;
        req.base_angle_rad = base_angle;
        req.bullet_count   = 5;
        req.spread_rad     = pi * 0.25f;
        (void)pattern.EmitSpread(req, enemy_bullets);
        // タイマーリセット
        e.fire_timer_ticks = e.fire_interval_ticks;
    }
}
```

### 2026/09/08

#### Texture描画処理の実装

TheMysteriousForestではPlayerやEnemyがTextureを保持するPer-Object形式だったが，zimovkaではTextureStoreによる中央管理方式を採用する．Per-Object方式は実装が直感的で依存を局所化できるが，メモリ上でテクスチャが重複したり，オブジェクトの解放タイミング，管理が難しくなる．

中央管理方式はIDによる管理と参照が可能でメモリ使用量が抑えられ，一元管理が可能である．もちろん依存がTextureStoreに集中してしまうデメリットがあるが，本作ではパフォーマンス面も考慮し中央管理方式を採用する．

Textureクラスの実装はシンプルなものとなり，ムーブの実装とテクスチャを持つクラスである．

```cpp
#ifndef ZIMOVKA_RENDERING_TEXTURE_HPP_
#define ZIMOVKA_RENDERING_TEXTURE_HPP_

#include <filesystem>
#include <utility>

#include <SDL2/SDL.h>

namespace zimovka{
/**
 * @brief SDL_TextureのRAIIラッパクラス
 * 
 */
class Texture{
private:
    SDL_Texture* texture_ = nullptr;
    int width_  = 0;
    int height_ = 0;

public:
    // デフォルトコンストラクタ
    Texture() = default;
    // SDL_Texture*を受け取るコンストラクタ
    Texture(SDL_Texture* texture, int width, int height) noexcept
        : texture_(texture), width_(width), height_(height){}
    ~Texture();
    // コピー禁止
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;
    // ムーブは許可
    Texture(Texture&& other) noexcept{
        Swap(other);   // 所有権を奪われたので無効化
    }
    Texture& operator=(Texture&& other) noexcept{
        // 異なるtexture_への=演算子によるムーブ
        if(this != &other){
            Reset();    // 左辺のtexture終了処理
            Swap(other);
        }
        return *this;   // ムーブされたメンバを返却
    }

    // 画像ファイル読み込み
    void Load(
        SDL_Renderer* renderer, 
        const std::filesystem::path& path
    );
    void Reset() noexcept;
    
    // getter
    SDL_Texture* Get() const noexcept{
        return texture_;
    }
    int Width() const noexcept{
        return width_;
    }
    int Height() const noexcept{
        return height_;
    }
    bool IsValid() const noexcept{
        return texture_ != nullptr;
    }
private:
    void Swap(Texture& other) noexcept{
        std::swap(texture_, other.texture_);
        std::swap(width_,   other.width_);
        std::swap(height_,  other.height_);
    }
};
}   // namespace zimovka

#endif  // ZIMOVKA_RENDERING_TEXTURE_HPP_

```

TextureStoreクラスもシンプルに，IDによってテクスチャを参照できるような機能のみを積んでいる：

```cpp
#ifndef ZIMOVKA_RENDERING_TEXTURESTORE_HPP_
#define ZIMOVKA_RENDERING_TEXTURESTORE_HPP_

#include <array>
#include <cstddef>
#include <filesystem>

#include <SDL2/SDL.h>

#include "zimovka/rendering/Texture.hpp"
#include "zimovka/rendering/TextureId.hpp"

namespace zimovka{
/**
 * @brief 各テクスチャを管理するクラス
 * 
 * 全Textureはゲーム開始前にすべてする読み込む
 */
class TextureStore{
private:
    static constexpr std::size_t COUNT = 
        static_cast<std::size_t>(TextureId::Count);
    // 現状は固定なのでHash Map(unordered_map)ではなくarray
    std::array<Texture, COUNT> textures_{};

public:
    // 全assetsの読み込み
    void LoadAll(
        SDL_Renderer* renderer, 
        const std::filesystem::path& asset_root
    );
    const Texture& GetTexture(TextureId id) const;
};
}

#endif  // ZIMOVKA_RENDERING_TEXTURESTORE_HPP_

```

#### モック用画像について

あくまでTextureの実装の検証のために単色矩形を作成した(ImageMagick)：

```bash
convert -size 32x32 xc:"#4488ff" player.png && \
convert -size 32x32 xc:"#ff4444" enemy_prototype.png && \
convert -size 8x8  xc:"#ffff44" player_bullet.png && \
convert -size 8x8  xc:"#ff88ff" enemy_bullet.png && \
convert -size 480x640 xc:"#223344" stage1_background.png
```

ただし，単色矩形で制作を進めると，当たり判定やゲーム難易度の調整に支障が出る．

- 透明部分の確認
- 中心
- シルエットの間隔
- **当たり判定と見た目の差分**
- 弾の見た目

そのため，シルエットがわかるようにした検証用スプライトシートを作成する．

各アセットは次のようなサイズ感で作成を進めていく：

| Asset             | 仮の表示サイズ | モック内容                             |
| ----------------- | -------------: | -------------------------------------- |
| Player            | 48×48         | 人形                                   |
| Small Enemy       | 40～48×40～48 | 円形・砲塔・小型機などPlayerと形を区別できるもの |
| Player Bullet     |      8×16程度 | 細長い明るい弾                         |
| Enemy Bullet      | 12～16×12～16 | 円形、明るい中心＋明確な外周           |
| Stage1 background |   960×720程度 | 低コントラストの工業都市/雪原blockout  |

この時点で当たり判定と見た目をずらして確認していく(当たり判定が見た目より小さめ)．

### 2026/09/10

#### Textureの改修

初期Textureの実装はメモリリークの可能性があった．単純に`texture_`を破棄する構成であったため，新しいテクスチャを同一のTextureで読み込むと，過去の分がメモリ上に残ってしまう．内部的にも`Reset()`を読んでいないので，`SDL_Texture`が破棄されないことがわかる．
そこで，仮の受け皿としてローカル変数で一度受けた後，コミットする方式を採用した．

また，ZimovkaはLinux/Windows対応を目標に掲げているため，`IMG_Load(path.c_str())`もNGである．つまり，`std::filesystem::path::value_type`がLinux/Windowsで異なるのである．そのため，path.string()でASCIIで取得することで差分を吸収する．

```cpp
/**
 * @brief 画像からtextureを作成する
 * 
 * @param renderer 
 * @param path 
 */
void Texture::Load(
    SDL_Renderer* renderer, 
    const std::filesystem::path& path
)
{
    // 引数チェック
    if(!renderer){
        throw std::invalid_argument(
            "Texture::Load renderer is null. "
        );
    }
    // Linux/Windows双方で対応できるようにpath_stringで受ける
    const std::string path_string = path.string();
    // Surface: RAMに保存されたピクセルデータ管理用構造体
    SDL_Surface* surf = IMG_Load(path_string.c_str());
    // 読み込みできなければ終了
    if(!surf){
        throw std::runtime_error(std::string("IMG_Load failed: ") + path.string() + " | " + IMG_GetError());
    }
    // surface→texureを構成
    // まず変数で受け取る(再Loadでのリーク防止用)
    SDL_Texture* new_texture = SDL_CreateTextureFromSurface(renderer, surf);
    // texture_ = SDL_CreateTextureFromSurface(renderer, surf);
    if(!new_texture){
        SDL_FreeSurface(surf);  // surfaceを解放しておく
        throw std::runtime_error(std::string("Texture creation failed. ") + SDL_GetError());
    }
    // メンバ変数設定(リーク防止用の仮)
    const int new_width  = surf->w;
    const int new_height = surf->h;
    SDL_FreeSurface(surf);

    // ここまで処理が成功してから旧Textureを破棄
    Reset();
    // 新Textureをセット
    texture_ = new_texture;
    width_   = new_width;
    height_  = new_height;
}
```

#### SpriteRendererの諸注意

スプライト描画用のクラスのSpriteRenderer::Draw()は，これまでの経験でSDL_Rectを使用していたが，SDL_Rectはint型であるため，描画座標が整数に丸められてしまう．そのため，低速移動時に1px単位でブレる可能性がある．そのため，float型対応の`SDL_FRect`を使用した．

```cpp
/**
 * @brief テクスチャをスプライトとして描画する
 *
 * 中心座標を基準にsize分の矩形を描画
 * SDL_RenderCopyExを利用するため回転・反転が可能
 *
 * ※Playerなどと同様に座標は中心(center)で管理
 * @param texture  描画するテクスチャ
 * @param params   描画パラメータ(中心座標・サイズ・回転・反転)
 */
void SpriteRenderer::Draw(
    const Texture& texture,
    const SpriteDrawParams& params
)
{
    // 描画用矩形の構成※FRectはfloat
    const SDL_FRect dst{
        params.center.x - params.size.x * 0.5f,
        params.center.y - params.size.y * 0.5f,
        params.size.x,
        params.size.y,
    };
    // flip_xがtrueで反転
    const SDL_RendererFlip flip =
        params.flip_x ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE;
    // dstがfloatなのでFを仕様
    SDL_RenderCopyExF(
        renderer_,
        texture.Get(),
        nullptr,        // src rect: nullptr = テクスチャ全体
        &dst,
        params.angle_deg,
        nullptr,        // center: nullptr = dst矩形の中心
        flip
    );
}
```

### 2026/09/11

#### renderingディレクトリの整理

renderingディレクトリ直下に描画処理関係のファイルが多くあり，保守性が低下していることを踏まえてサブディレクトリを作成し整理する．
構造としては次の通り：

```text
include/zimovka/
├── engine/
│   ├── update/
│   │   └── UpdatePipeline.hpp
│   └── rendering/
│       └── RenderPipeline.hpp
│
└── rendering/
    ├── texture/
    │   ├── TextTexture.hpp
    │   ├── Texture.hpp
    │   ├── TextureId.hpp
    │   └── TextureStore.hpp
    │
    ├── sprite/
    │   ├── SpriteDrawParams.hpp
    │   └── SpriteRenderer.hpp
    │
    ├── PrimitiveRenderer.hpp
    ├── Renderer.hpp
    └── Color.hpp
```

### 2026/09/12

#### glibcとMSVCの差異

glibc(Linux)とMSVC(Windows)は三角関数などの計算で実装に差異があることが判明した．ざっくりと調べた限り，例えばfloat(単精度浮動小数点)の計算を行う際，glibcは内部の計算でも単精度浮動小数点で計算しているが，MSVCの場合は内部では倍精度浮動小数点で計算した後単精度浮動小数点で返しているため，1ULP(Unit in Last Place)という仮数部の最小単位で誤差が発生する．つまり，LinuxとWindows間でリプレイを共有した場合，誤差の蓄積でリプレイ結果が変わる可能性がある．

こんな感じの誤差が蓄積する可能性がある：

```text
Linux:
atan2 → 1.23456776...
cos   → 0.329929...

Windows:
atan2 → 1.23456764...
cos   → 0.329930...
```

すると誤差蓄積で次のような結果になり，リプレイの再現性が失われる：

```text
velocity
↓
position += velocity * dt
↓
数百tick蓄積
↓
collision境界を跨ぐ
↓
Enemy撃破/Player被弾の有無が変化
↓
以降のsimulation全体が分岐
```

#### リプレイの互換性は優先度を下げる

この誤差への対応をする場合は，自作の数学ライブラリを作成する必要がありコストが高いので，ひとまずはLinux/Windows間のリプレイ互換性をオミットし，次のような契約を定義する．

Zimovkaでは，同ゲームバージョン・同プラットフォームでのみリプレイ互換性を保証する．(厳密には同一のビルドのみ)

ただし，ユーザからリプレイ互換性について要望があがるなど，将来的に対応に迫られる可能性はもちろんあるため，切り替えられるようなラッパを準備して起きて，数学ライブラリの実装時に交換を用意にする境界を作成しておく方針で進める：

GameplayMath.hpp

```cpp
#ifndef ZIMOVKA_MATH_GAMEPLAYMATH_HPP_
#define ZIMOVKA_MATH_GAMEPLAYMATH_HPP_

#include "zimovka/core/Vec2.hpp"

namespace zimovka::GameplayMath {

inline constexpr std::uint32_t VERSION = 1;

[[nodiscard]]
float AimAngleRad(
    const Vec2& origin,
    const Vec2& target
) noexcept;

[[nodiscard]]
Vec2 VelocityFromAngle(
    float angle_rad,
    float speed
) noexcept;

}

#endif
```

#### コンパイラ設定

数学ライブラリと同じような理由でコンパイラのフラグに注意が必要である．原則次のコンパイラフラグは使用しない．
これらコンパイラフラグはFMA演算(浮動小数点数融合積和演算命令)と呼ばれる演算を行う．FMAとは積和演算を1回で行うことで，精度や速度が向上する．しかし順序変更がなされるため，計算結果が変化する可能性がある．

GCC/Clang：

- -ffast-math
  - IEEE/ISO規定のルールに従わない変換
  - 演算時の精度の変化(excess precision)がある
- -Ofast
  - パフォーマンスのため`-O3`と同等かそれ以上に高速化を優先する演算処理をする
  - -ffp-contract=off を必要なら使う

MSVC：

- /fp:precise
  - 演算時の精度の変化(excess precision)がある
- /fp:fast
  - 浮動小数点演算の順序変更などパフォーマンス最優先の最適化をする

### 2026/09/15

#### atan(0, 0)について

多くの処理系やプログラミング言語で，atan(0, 0)はゼロを返すようになっている．C++においても，IEC60559に準拠している処理系では，符号を保持しつつ0を返すようになっている．

zimovkaでもそれに準拠してよいが，プラットフォームによって結果が変わる可能性がある`atan(0, 0)==0`については，依存しない方向にしたいので，GameplayMath内で定義することにした：

```cpp
/**
 * @brief 原点から対象を狙う角度をatan2()で計算する
 * 
 * ※atan(0, 0)=0と定義している
 * @param origin 
 * @param target 
 * @return float 
 */
float AimAngleRad(const Vec2& origin, const Vec2& target) noexcept{
    const Vec2 delta = target - origin;
    // atan(0, 0)=0であると定義
    if(delta.x == 0.0f && delta.y == 0.0f){
        return 0.0f;
    }
    return std::atan2(delta.y, delta.x);
}
```

### 2026/09/16

#### Textureクラスのテストについて

TextureはどうしてもSDLが絡み，かつ画像の読み込みも必要になる．Load()は重要な関数であるためテストの実施は必要である．そのため，フィクスチャを準備して`tests_image`ディレクトリを作成→テスト用画像の読み込み→テスト完了後削除，という流れでテストを追加した．

```cpp
// ──────────────────────────────────────────────────────
// 実画像ファイルを使ったロードテスト
//
// SetUpTestSuiteでSDLを一度だけ初期化し，4×4 BMPをZIMOVKA_TEST_IMAGE_DIRに生成する
// TearDownTestSuiteで画像ディレクトリごと削除しSDLを終了することで，テスト完了前後の状態は一致する
// ──────────────────────────────────────────────────────
namespace {

class TextureLoadTest : public ::testing::Test {
protected:
    static SDL_Window*           window_;
    static SDL_Renderer*         renderer_;
    static std::filesystem::path valid_image_path_;
    static bool                  sdl_ready_;

    static void SetUpTestSuite() {
        // ヘッドレス環境対応: オフスクリーンドライバを使用
        SDL_setenv("SDL_VIDEODRIVER", "offscreen", /*overwrite=*/1);
        if (SDL_Init(SDL_INIT_VIDEO) != 0) { return; }

        window_ = SDL_CreateWindow("test", 0, 0, 4, 4, SDL_WINDOW_HIDDEN);
        if (!window_) { SDL_Quit(); return; }

        renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
        if (!renderer_) {
            SDL_DestroyWindow(window_);
            window_ = nullptr;
            SDL_Quit();
            return;
        }

        // テスト用 4×4 BMP を生成
        namespace fs = std::filesystem;
        const fs::path dir = fs::path(ZIMOVKA_TEST_IMAGE_DIR);
        fs::create_directories(dir);
        valid_image_path_ = dir / "test_4x4.bmp";

        SDL_Surface* surf = SDL_CreateRGBSurface(0, 4, 4, 24, 0, 0, 0, 0);
        if (surf) {
            SDL_SaveBMP(surf, valid_image_path_.string().c_str());
            SDL_FreeSurface(surf);
        }

        sdl_ready_ = (renderer_ != nullptr) && fs::exists(valid_image_path_);
    }

    static void TearDownTestSuite() {
        namespace fs = std::filesystem;
        const fs::path dir = fs::path(ZIMOVKA_TEST_IMAGE_DIR);
        if (fs::exists(dir)) { fs::remove_all(dir); }

        if (renderer_) { SDL_DestroyRenderer(renderer_); renderer_ = nullptr; }
        if (window_)   { SDL_DestroyWindow(window_);     window_   = nullptr; }
        SDL_Quit();
    }

    void SetUp() override {
        if (!sdl_ready_) {
            GTEST_SKIP() << "SDL renderer not available";
        }
    }
};

SDL_Window*           TextureLoadTest::window_           = nullptr;
SDL_Renderer*         TextureLoadTest::renderer_         = nullptr;
std::filesystem::path TextureLoadTest::valid_image_path_;
bool                  TextureLoadTest::sdl_ready_        = false;

} // namespace
```

### 2026/09/17

#### NOLINT(bugprone-use-after-move)

コンパイラに伝えるためのメタコメント．通常は，ムーブされて所有権を放棄したオブジェクトを参照するとエラーになる．そのチェックを行単位でチェックを無効化できる機能．clang-tidyというツールが警告を発さないようにするが，バグを握りつぶすことになりかねない．

テストなど意図した箇所でのみ使用するべきである．

#### 画面レイアウト

論理解像度として960 × 720をベースとする．

```text

┌─────────────┬───────┐
│                          │              │
│                          │    AMMO      │
│                          │              │
│       PLAYFIELD          │    RELOAD    │
│        640×720          │              │
│                          │    BOMB      │
│                          │              │
│                          │   PORTRAIT   │
│                          │              │
└─────────────┴───────┘
         640 px                 320 px
```

### 2026/09/22

#### コンパイル時のチェック

画面構成が定まったので`ScreenLayout.hpp`に定義している．この定義が変化しないことを保証するために，static_assertを設ける：

```cpp
#ifndef ZIMOVKA_CONFIG_SCREENLAYOUT_HPP_
#define ZIMOVKA_CONFIG_SCREENLAYOUT_HPP_

namespace zimovka{
namespace ScreenLayout{
    
inline constexpr float LOGICAL_WIDTH  = 960.0f;      // 画面全体の幅
inline constexpr float LOGICAL_HEIGHT = 720.0f;      // 画面全体の高さ

inline constexpr float PLAYFIELD_X      = 0.0f;      // ゲームプレイ領域左端
inline constexpr float PLAYFIELD_Y      = 0.0f;      // ゲームプレイ領域上端
inline constexpr float PLAYFIELD_WIDTH  = 640.0f;    // ゲームプレイ画面幅
inline constexpr float PLAYFIELD_HEIGHT = 720.0f;    // ゲームプレイ画面高さ

inline constexpr float HUD_X      = 640.0f;   // HUD左端
inline constexpr float HUD_Y      = 0.0f;     // HUD上端
inline constexpr float HUD_WIDTH  = 320.0f;   // HUD幅
inline constexpr float HUD_HEIGHT = 720.0f;   // HUD高さ

inline constexpr float HUD_MARGIN = 24.0f;    // HUD隙間

// 画面上の定義であり広範囲に影響するので，コンパイル時にチェックする
static_assert(PLAYFIELD_X + PLAYFIELD_WIDTH  == HUD_X         );
static_assert(PLAYFIELD_Y + PLAYFIELD_HEIGHT == HUD_HEIGHT    );
static_assert(HUD_X       + HUD_WIDTH        == LOGICAL_WIDTH );
static_assert(HUD_Y       + PLAYFIELD_HEIGHT == LOGICAL_HEIGHT);
static_assert(HUD_X            == PLAYFIELD_WIDTH);
static_assert(PLAYFIELD_HEIGHT == LOGICAL_HEIGHT );
static_assert(HUD_HEIGHT       == LOGICAL_HEIGHT );

} // namespace ScreenLayout
} // namespace zimovka

#endif  // ZIMOVKA_CONFIG_SCREENLAYOUT_HPP_

```

このコンパイル時に値が意図した通りであるかをチェックすることを，compile-time check/validation/invariantなどという．
なお，浮動小数の定数ではあるが，今回は事実上整数値であるため単純な比較で問題ない認識である．

#### HudViewのリロード進捗

Hudのリロード進捗はHudRenderer側でclamp処理をしていたが，Hudは完全にスナップショットを受け取って描画するだけの役割なので，RenderPipeline側でclamp処理をするように修正．当該clamp処理は次のもの：

```cpp
// リロード進捗: [0.0, 1.0]にclampしてViewModelに渡す
    // ※リロード中でない場合やduration=0の場合は0.0のまま
    float reload_progress = 0.0f;
    if(weapon_state.IsReloading() && weapon_config.reload_duration_ticks > 0){
        reload_progress = std::clamp(
            1.0f - static_cast<float>(weapon_state.reload_ticks_remaining)
                 / static_cast<float>(weapon_config.reload_duration_ticks),
            0.0f, 
            1.0f
        );
    }
```

#### RenderPipelineにclip処理を追加

clip処理とは，SDLの関数である`SDL_RenderSetClipRect`を用いた描画領域制限処理のこと．こちらの関数を用いることで，指定した矩形の範囲外に出た描画対象のテクスチャなどは，切り取り(clip)される．現状はRenderPipelineの描画順序によって，描画を上書きすることでプレイ領域とHUD領域を区別しているが，これは少々強引であるため，SDLの`SDL_RenderSetClipRect`を用いる：

```cpp
/**
 * @brief プレイ領域外に出た部分をクリップ(カット)する矩形を設定する
 * 
 * SDL_RenderSetClipRectで描画領域を制限する
 * 
 * @param x 
 * @param y 
 * @param w 
 * @param h 
 */
void Renderer::SetClipRect(int x, int y, int w, int h){
    // SDL_Rectへ変換
    const SDL_Rect rect{x, y, w, h};
    // 描画領域制限矩形設定(rectはポインタで渡す)
    if(SDL_RenderSetClipRect(renderer_, &rect) != 0){
        throw std::runtime_error(std::string("SDL_RenderSetClipRect failed. ") + SDL_GetError());
    }
}

/**
 * @brief 描画領域制限用clip矩形の削除処理
 * 
 * SDL_RenderSetClipRectを解除する
 */
void Renderer::ClearClipRect(){
    if(SDL_RenderSetClipRect(renderer_, nullptr) != 0){
        throw std::runtime_error(std::string("SDL_RenderSetClipRect failed. ") + SDL_GetError());
    }
}
```

この関数を導入した都合上，RenderPipelineにRenderを追加している．使い方はこんな感じになる：

```cpp
/**
 * @brief 規定の順序で各種の描画処理を行う
 *
 * 処理順序は
 * Background
 * Enemy
 * Player Bullet
 * Enemy Bullet
 * Player
 * Effects
 * Debug collision
 * HUD
 *
 * @param gameplay: const取得用
 * @param renderer
 * @param sprites
 * @param primitives
 * @param texutures
 * @param draw_debug_collision
 */
void RenderPipeline::RenderFrame(
    const UpdatePipeline& gameplay,
    Renderer&             renderer,
    SpriteRenderer&       sprites,
    PrimitiveRenderer&    primitives,
    const TextureStore&   texutures,
    bool draw_debug_collision
) const
{
    using namespace ScreenLayout;

    // ── ゲームプレイ領域描画 ─────────────────────────────────
    // HUD領域へゲームオブジェクトがはみ出さないようにクリップする
    renderer.SetClipRect(
        static_cast<int>(PLAYFIELD_X),
        static_cast<int>(PLAYFIELD_Y),
        static_cast<int>(PLAYFIELD_WIDTH),
        static_cast<int>(PLAYFIELD_HEIGHT)
    );

    // Enemy描画
    ...

    // ── HUD描画 ──────────────────────────────────────────────
    // HUD領域にクリップを切り替え
    renderer.SetClipRect(
        static_cast<int>(HUD_X),
        static_cast<int>(HUD_Y),
        static_cast<int>(HUD_WIDTH),
        static_cast<int>(HUD_HEIGHT)
    );

    // UpdatePipelineから表示用データのスナップショットを構築する
    ...
    hud_renderer.Render(hud_model, primitives);

    // すべての描画が終わったらクリップを解除する
    renderer.ClearClipRect();
}
```

### 2026/09/29

#### コア機能の追加

zimovkaの形がある程度できた中で，EnemySpawnerを実装し30秒程度のデモプレイを実施した．その中で，いくつかゲームプレイを複雑に楽しくできそうなアイデアが出てきた：

- マニュアルリロード
- 敵弾と自機弾での対消滅
- 近接攻撃

特にリロードはやはりプレイしていて非常に欲しくなった．敵がいないのに連射してリロード，というのは没入感や作業感を増すと考えた．ゆくゆくはリロードタイミングによる威力向上の演出などを加えたい．

自機弾での対消滅は敵を倒す，弾を避ける，に加えて，逃げ道を作るという行動を可能にする．そのため，実装価値は高いと判断している．その他，武器によっては広範囲に弾を消せる(爆発)などを差別化も考えられる．

近接攻撃はまだ案の段階だが，例えば全体で50発しか撃てない，という制限を加え，弾の補給に近接攻撃，というアクションをさせても面白いと考えている．

### 2026/10/01

#### CollisionSystemの解決順序

Player BulletsとEnemy Bulletsの衝突が発生した際に，敵弾を打ち消す処理を追加している．これによって，弾を撃って回避するというアクションが追加された．また弾数制限があるため，回避と敵を倒すという2つのアクションを使い分けるという要素が生まれた．

この敵弾打ち消しについて，解決順序を整理する：

1. PlayerBullet vs EnemyBullet
2. PlayerBullet vs Enemy
3. Player vs EnemyBullet
4. Player vs Enemy

敵弾を打ち消す処理を最初にする．理由としては，例として`Player vs EnemyBullet`処理が最初に行われたとき，同一Tickで`PlayerBullet vs EnemyBullet`が解決できても衝突が確定してしまう．また，「自機弾が敵を倒す」と敵弾を消すが同時に発生しないようにしたいという理由もある．

そのため，CollisionSystemとUpdatePipelineでは最初に自機弾と敵弾の衝突判定を実施する：

```cpp
/**
 * @brief 当たり判定の検出処理
 * 被弾の解決はUpdateBombへ委譲するため，ここでは検出のみを行う
 *
 */
void UpdatePipeline::ResolveCollisions(
    bool& player_hit_out, 
    EnemyHitEvents& enemy_hit_out,
    BulletCancelEvents& bullet_cancel_out
)
{
    // Collision判定回数の初期化
    collision_system_.InitializeStatsAtBeginTick();
    // 1. Player Bullets vs Enemy Bullets
    bullet_cancel_out = collision_system_.ResolvePlayerBulletsVsEnemyBullets(
        player_bullets_,
        enemy_bullets_
    );
     // 2. PlayerBullet vs Enemy
    enemy_hit_out = collision_system_.ResolvePlayerBulletsVsEnemies(
        player_bullets_,
        enemy_system_
    );
    // 3. Player vs EnemyBullet(検出のみ，解決はUpdateBombで行う)
    const bool bullet_hit = collision_system_.CheckPlayerHitByBullets(
        player_system_.GetPlayer(),
        enemy_bullets_
    );
    // 4. Player vs Enemy
    const bool contact_hit = collision_system_.CheckPlayerHitByEnemies(
        player_system_.GetPlayer(), 
        enemy_system_
    );
    // 敵弾，敵との接触判定の結果で被弾判定を確定
    player_hit_out = bullet_hit || contact_hit;
}
```

### 2026/10/03

#### Player vs Enemy

敵との衝突判定を実装していなかったため追加．ただし，仕様として次の通り規定する：

Playerと衝突したEnemyは消滅しない(非活性にならない)

理由としては，敵との衝突で敵を倒せる(inactiveになる)場合，そのようなアクションがゲームに追加されプレイヤーに体当たりで倒すという選択肢が生まれる可能性がある．
また，プレイヤーの衝突で敵へダメージを与える，ということになればダメージを定義する必要がある．敵へダメージを与えるルートを今の段階で追加するべきではないと判断し，Enemyのdeactiveは実装しない．

### 2026/10/04

#### 弾の打ち消し

zimovkaは自機弾で敵弾を打ち消すことができる仕様にしている．しかし現状プレイしていて敵弾に当てるのがそもそも難しい．もちろん敵弾のサイズ調整で対応可能だが，見た目の大きさと当たり判定が異なるケースもあるため，弾のサイズを大きくするだけでは難易度調整などにも影響が出る．

自機弾についてはPlayerWeaponConfigで設定する機能がすでにあるため，こちらに打ち消し用の設定を乗せる．
具体的には，`bullet_cancel_radius`を用意して`BulletSystem::Spawn()`へ引数として渡してしまう．今後このような対応が必要になれば構造体によるSpawn引数管理を検討するが現状はこのように設定する．

また，Spawn()はこれまで引数が4つであったが引数が5になる関係上，APIが変化する影響を最小限に抑えるべく引数4つ版の内部で引数5つ版を呼ぶようにした．

責務の関係は次のようになる：

```text
PlayerWeaponConfig
        ↓
PlayerWeaponSystem
        ↓
Bullet
        ↓
CollisionSystem
```

PlayerWeaponConfig.hpp

```cpp
#ifndef ZIMOVKA_SYSTEMS_PLAYER_PLAYERWEAPONCONFIG_HPP_
#define ZIMOVKA_SYSTEMS_PLAYER_PLAYERWEAPONCONFIG_HPP_

#include <cstdint>

#include "zimovka/core/Vec2.hpp"
#include "zimovka/rendering/Color.hpp"

namespace zimovka{
/**
 * @brief プレイヤー弾や発射処理に関する設定
 * 
 * 静的な情報はこちらで管理する
 */
struct PlayerWeaponConfig{
    // 最大弾数
    std::uint32_t max_ammo = 6;
    // クールダウンなどの時間はTick(ゲームループ基準の間隔)で管理する
    // 連続射撃抑制用のクールダウン
    std::uint32_t shot_cooldown_ticks = 8;
    // 弾切れから装填完了までの固定時間
    std::uint32_t reload_duration_ticks = 90;
    // 弾の設定
    float bullet_speed = 720.0f;
    float bullet_radius = 3.0f;         // 通常の弾判定
    float bullet_cancel_radius = 9.0f;  // 敵弾打ち消し用の少し大きい半径
    Color bullet_color{120, 220, 255, 255};
    // 弾発射場所調整用のオフセット
    Vec2 muzzle_offset{0.0f, 0.0f};
};

}   // namespace zimovka

#endif  // ZIMOVKA_SYSTEMS_PLAYER_PLAYERWEAPONCONFIG_HPP_

```

Bullet.hpp

```cpp
#ifndef ZIMOVKA_SYSTEMS_BULLET_BULLET_HPP_
#define ZIMOVKA_SYSTEMS_BULLET_BULLET_HPP_

#include "zimovka/core/Vec2.hpp"
#include "zimovka/rendering/Color.hpp"

namespace zimovka{

/**
 * @brief 弾のデータ構造(コンポーネント)
 * 
 */
struct Bullet{
    // 活性非活性管理用
    bool active = false;
    // 座標
    Vec2 position{};    // x, y
    // 2次元の速度
    Vec2 velocity{};    // px/s
    // 弾半径
    float radius = 4.0f;
    // 打ち消し処理用の大きめの弾半径
    float cancel_radius = 0.0f;
    // 弾の色
    Color color{};
};

}   // namespace zimovka

#endif  // ZIMOVKA_SYSTEMS_BULLET_BULLET_HPP_

```

BulletSystem.cpp

```cpp
/**
 * @brief 弾を生成する関数(打ち消し用引数を考慮しない版)
 *
 *
 * @param position  初期座標
 * @param velocity  速度 (px/s)
 * @param radius    弾半径
 * @param color     弾色
 * @return true 生成成功 / false 引数不正かプール満杯
 */
bool BulletSystem::Spawn(
    const Vec2& position, const Vec2& velocity,
    float radius, Color color
)
{
    // 引数5版のSpawnを用いて打ち消し用半径と弾半径が同じ弾を生成する
    return Spawn(position, velocity, radius, radius, color);
}

/**
 * @brief 弾を生成する関数(inactive → activeの状態遷移)
 *
 * next_spawn_idx_から始めて循環しながら空(!active)スロットを探す
 * 弾は生成された順に期限切れになる可能性が高い(傾向がある)
 * →よって，循環インデックスにより平均的にO(1)で空きを見つけられる
 * 空きスロットによっては最悪計算量(O(N))
 *
 * @param position      初期座標
 * @param velocity      速度 (px/s)
 * @param radius        弾半径
 * @param cancel_radius 打ち消し用半径(>= radius)
 * @param color         弾色
 * @return true 生成成功 / false 引数不正かプール満杯
 */
bool BulletSystem::Spawn(
    const Vec2& position, const Vec2& velocity,
    float radius, float cancel_radius, Color color
)
{
    // 無効な半径や無限大な値はfalse
    if(radius <= 0.0f 
    || cancel_radius < radius
    || !IsFinite(position)
    || !IsFinite(velocity)
    || !std::isfinite(radius)
    || !std::isfinite(cancel_radius))
    {
        return false;
    }
    // bulletsのプールサイズ取得，満杯時は即return
    const std::size_t size = bullets_.size();
    if(active_count_ >= size){
        return false;
    }
    // サイズ分連番で走査
    for(std::size_t i = 0; i < size; ++i){
        // 次に出現するインデックスを設定(0〜最大弾数の周期で回る)
        const std::size_t idx = (next_spawn_idx_ + i) % size;
        // inactiveな弾を発見したら表示
        if(!bullets_[idx].active){
            bullets_[idx].active        = true;
            bullets_[idx].position      = position;
            bullets_[idx].velocity      = velocity;
            bullets_[idx].radius        = radius;
            bullets_[idx].cancel_radius = cancel_radius;
            bullets_[idx].color         = color;
            // 次のSpawn()は1つ後のスロットから探す
            next_spawn_idx_ = (idx + 1) % size;
            ++active_count_;
            return true;
        }
    }
    // 全配列を走査してinactiveがゼロ=プールが満杯
    return false;
}
```

### 2026/10/07

#### CIの導入

zimovkaのコード品質やビルドの担保のため，CIを導入した．zimovkaのリポジトリはpublicで公開しているため，Github Actionsを利用することにした．

※CI：継続的インテグレーション(Continuous Integration)のこと．開発したコードを高頻度にメインコードへマージし，自動的にビルド・テストを実施してコード品質を確保しつつ，コードのコンフリクト発生確率や修正コストを減らす．

#### Github Actionsの導入

新たに次のディレクトリを作成し，CIのジョブを定義したYAMLファイルを配置する：

```bash
mkdir ./github/workflows
cd ./github/workflows
echo "" > ci.yml
```

YAMLファイル名は自由に決められるが，配置場所は必ず`.github/workflows`でなければならない．
このYAMLファイルをコミットすると，GiuhubのリポジトリページのActionsタブから自動的にCIが始まる．

今回は次のようなYAMLファイルを配置した．コメントにどのような動作をさせるかを記述している．

構成としては次のようになっている．

1. build-and-testでDebug/Releaseの双方でテストする
   - install SDL2→cmake→build→test
2. sanitizerでメモリリークなどをチェック
   - cmake (CXX_FLAGS + EXE_LINKER_FLAGS両方にfsanitize)
   - → build
   - → test(ASAN/UBSAN/LSAN_OPTIONS設定)
     - SDL2の既知のメモリリークはsuppressionsで抑制

```yaml
# zimovka用CI定義用ワークフローファイル
# ワークフローの名前
name: CI

# ワークフローのトリガー
on: 
  push:  # pushで動作する
    branches: [main, develop] # 
  pull_request:
    branches: [main]

# 実行するジョブの定義
jobs: 
  # 1. 通常のビルド・テスト(Debug/Releaseビルド両方)
  build-and-test:
    runs-on: ubuntu-latest  # Ubuntuのコマンドを使う
    strategy:
      matrix:   # strategy.matrixでジョブを並列実行できる
        build_type: [Debug, Release]
    steps:  # 実行する処理(コマンド)
      - uses: actions/checkout@v4
      - name: Install SDL2
        run: sudo apt install -y libsdl2-dev libsdl2-image-dev libsdl2-ttf-dev libsdl2-mixer-dev
      - name: Configure
        run: cmake -B build -DCMAKE_BUILD_TYPE=${{ matrix.build_type }}
      - name: Build tests
        run: cmake --build build --target zimovka_tests -j$(nproc)
      - name: Run tests
        run: ./bin/zimovka_tests

  # 2. サニタイザービルド(UBやメモリ安全性検証)
  sanitizer:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - name: Install SDL2
        run: sudo apt install -y libsdl2-dev libsdl2-image-dev libsdl2-ttf-dev libsdl2-mixer-dev
      - name: Configure with ASan + UBSan
        # fsanitize=address,undefined: 実行時のメモリ関係の不具合，未定義動作を検知する
        # fno-omit-frame-pointer: フレームポインタ(スタック領域のレジスタ)を必ず保持して解析を手助けする
        # CMAKE_EXE_LINKER_FLAGS: cmakeのtry_compile/FetchContentがリンク時にもsanitizer runtimeを探せるよう設定する
        run: |
          cmake -B build \
            -DCMAKE_BUILD_TYPE=Debug \
            -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" \
            -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
      - name: Build tests
        run: cmake --build build --target zimovka_tests -j$(nproc)
      - name: Run tests
        run: ./bin/zimovka_tests
        env: # ASAN/UBSANでエラー検知時にプログラムを停止(1)
          ASAN_OPTIONS: halt_on_error=1
          UBSAN_OPTIONS: halt_on_error=1
          # SDL2がLinux上でD-Bus/glibのシングルトン接続を保持するfalse positiveを抑制
          LSAN_OPTIONS: suppressions=tests/lsan_suppressions.txt

```

#### SDL2の既知のメモリリークについて

このノートでも触れているが，SDLには既知のメモリリークのバグがある．D-Bus起因のメモリリークであり，こちらはzimovkaのコード起因のメモリリークではない．しかしこのままではASanで必ずエラーとなりCIの意味がないため，このリークを無視するようにLSanサプレッションファイル(LSan suppression file)をtestsディレクトリへ用意した．

./docs/ci_ASan_result_20261008.txtにある`libSDL2-2.0.so.0`の部分でリークしていることから，SDLによる内部初期化でD-Bus接続の初期化を行っていると推測できる．テクスチャのテスト時に生じていることから，Linuxのウィンドウシステムとの接続で初期化処理が走ったと推測している．

リーク時のスタックトレース：

> #21 0x7eff7489170f  (/lib/x86_64-linux-gnu/libSDL2-2.0.so.0+0x6d70f) (BuildId: 832936b3309cbf275a4c7cb4f642c4fea4cbf33f)
> #22 0x5611d8fb562b in SetUpTestSuite /home/runner/work/project-zimovka/project-zimovka/tests/test_Texture.cpp:176
> #23 0x5611d90d6536 in testing::TestSuite::RunSetUpTestSuite() /home/runner/work/project-zimovka/project-zimovka/build/_deps/googletest-src/googletest/include/gtest/gtest.h:795
> #24 0x5611d913f607 in void testing::internal::HandleSehExceptionsInMethodIfSupported<testing::TestSuite, void>(testing::TestSuite*, void (testing::TestSuite::*)(), char const*) /home/runner/work/project-zimovka/project-zimovka/build/_deps/googletest-src/googletest/src/gtest.cc:2612

既知のメモリリークの検出を，次のように記述することで「リーク報告のスタックトレース内のこの文字列を含むフレームを無視する」ことができる．これによってメモリリークの検知を抑制する：

```text
# SDL2 on Linux initializes D-Bus/glib connections as process-lifetime singletons.
# These are never explicitly freed, causing false positives with LSAN.
# This is a known SDL2 issue, not a zimovka bug.
leak:libSDL2
```

LSan Suppressionsの書き方は簡単で，`leak:<マッチさせる文字列>`と記述すれば，スタックトレース内のこの文字列を含むフレームを無視する．上述の引用でも，`libSDL2`の文字列が見えている．また，今回はunknown moduleフレーム(ここがおそらくD-Bus)が多いため，SDL2のフレームに焦点を当て，既知のメモリリークであることに留意してlinSDL2を指定している．

より限定的にするなら，`leak:SDL_Init`や`leak:libdus`も有効と思われる．

### 2026/10/09

#### BossSystemについて

TheMysteriousForestではBossはEnemyを継承していたが，zimovkaではEnemyを継承しない．理由としてはEnemyはスクリプトに応じて特定のパターンを遷移するが(active→fire→...→inactive)，Bossはinactive→activeで演出が入り，active→fight→defeat→clearのようにステージの進行に直接影響する．

また，BossのHP状態などがイベントに直結しており，原則単一個体である．そのため，Enemyを継承するとBossの実装の影響でEnemy側にBoss特有の実装が混ざってしまう．そのため，Bossは独立したサブシステムで実装する．

ここまでのzimovkaはEnemySpawnerが実質ステージ進行を担っていたが，Bossの実装で正式にステージの時系列管理が重要となってくる．そのため，StageManagerを小規模で実装していきたい．

### 2026/10/10

#### BossSystemの遷移

BossSystemのStart()を呼ぶ際に，ステージの進行状況を導入した．まだ小さい状態であり，Normal, Boss, Clearedの3状態を持つenum classである．
ここでBossIntroのような状態を持っていないのは，BossStatusでEnteringが存在しているからである．StagePhaseとの2重管理になるため省いているが，ステージ進行の状態管理という面ではボスのイントロ処理をStagePhaseに移管する想定で考えている．

ボスの状態遷移に対して，次のような描画，攻撃，ダメージの処理を想定している：

```text
Inactive：描画なし / 発射なし / 被ダメージなし
   ↓
Entering：描画あり / 発射なし / 被ダメージなし
   ↓
Fighting：描画あり / 発射あり / 被ダメージあり
   ↓ HP=0
Defeating：描画あり / 発射なし / 被ダメージなし
   ↓ 撃破演出完了
StageCleared
```

StagePhase.hpp

```cpp
#ifndef ZIMOVKA_STAGES_STAGEPHASE_HPP_
#define ZIMOVKA_STAGES_STAGEPHASE_HPP_

#include <cstdint>

namespace zimovka{
/**
 * @brief ステージの進行状態を管理するenum
 * 
 */
enum class StagePhase : std::uint8_t{
    Normal, 
    Boss, 
    Cleared, 
};
} // namespace zimovka

#endif  // ZIMOVKA_STAGES_STAGEPHASE_HPP_

```

StagePhase.hpp

```cpp
#ifndef ZIMOVKA_SYSTEMS_BOSS_BOSSSTATUS_HPP_
#define ZIMOVKA_SYSTEMS_BOSS_BOSSSTATUS_HPP_

#include <cstdint>

namespace zimovka{
/**
 * @brief ボスの状態遷移管理用enum
 * 
 */
enum class BossStatus : std::uint8_t{
    Inactive,   // 非活性
    Entering,   // ボス導入
    Fighting,   // 戦闘状態
    Defeating,  // 敗北

    Count,      // 門番
};
} // namespace zimovka

#endif  // ZIMOVKA_SYSTEMS_BOSS_BOSSSTATUS_HPP_

```

### 2026/10/22

#### ボスの"戦闘の"状態遷移

BossSystemを作成したため，CI→pull request→Mergeのステップを経てmainブランチへ取り込んだ．
次のfeatureではボスの撃破演出とステージクリアを実装してステージのサイクルを完成させ，面白さを高めていきたい．

ボスの現状の状態遷移(BossStatus)は次の通り：

```text
Inactive
    ↓
Entering
    ↓
Fighting
    ↓
Defeating
    ↓
終了
```

これはボスそのものの状態遷移である．戦闘状態の遷移，例として通常攻撃→必殺技→通常攻撃→......というような状況の変化をボス戦の基盤として，ボスのパターンを変化させたい．この状態遷移は，Fightingの状態を細分化した状態とも言える．つまりこんな感じ：

```text
Inactive
    ↓
Entering
    ↓
Fighting→→→↓
    ↓        ↓
    ↓      NormalAttack
    ↓        ↓
    ↓      SpecialAttack
Defeating     ↓  
    ↓         
終了         
```

このようにfightingの状態を拡張したいが，BossStatusに追加してしまうと`IsFighting()`が複雑になる．なぜならfightingではないがNormalAttackはIsFighting()がtrueになるべきで......と場合分けが難しくなる．

そこで，BossStatusはライフサイクルの管理，BossAttackStepでボスの攻撃状態を管理する方針で進めたい．

### 2026/10/23

#### ボスの撃破について

① Boss撃破とPlayer被弾が同じtickに発生したら？

現在の衝突判定順序では，PlayerBullet vs Bossの被弾判定→Playerの被弾判定である．しかしボスの敗北イベント伝搬はCollisionSystemの後段で処理される．つまりステージクリアとPlayerの被弾が同時に発生してしまう可能性がある．

zimovkaの仕様として，「Bossの撃破が発生したタイミングでの被弾は無効として，プレイヤーの勝利を優先する」という仕様で決定したい．
違和感や理不尽感が少なくなると考えている．

② StageClear後に何が動くのか？

ステージクリアとなったとき，敵や弾が動き続けるとゲームの状態にメリハリがない．そのため，描画するオブジェクトや更新するオブジェクトの対象を選定しないといけない．また，この段階ではステージ1のクリアの後は何もない．そのため，ゲームクリアの演出のみを描画・処理するようにすれば良いと考える．

### 2026/10/24

#### Bossの状態遷移

ボスの状態遷移は，Defeatingで負け状態を開始するところから始める．DefeatingはHPが0になった際に判定される．このとき，Boss内で敗北演出状態を計測するメンバ変数`defeating_ticks_remaining`を用いて，演出時刻を管理する．

このDefeatingが完了した時点で，BossEventsがDefeatAnimationComplete状態へ遷移する．これはStageStatement::Clearedの状態であり，またクリア演出の開始のトリガでもある．

```text
UpdatePipeline
         │
         ↓
    BossSystem::Defeating
         │
         │ 演出終了
         ↓
    BossEvents::DefeatAnimationComplete
         │
         ↓
    UpdatePipeline
         │
         ├── StageStatement::Cleared
         └── GameplayTickEvents::stage_clear_started
```

### 2026/10/26

#### Boss関係の状態・イベント群の整理

Boss関係の処理はステージ進行と関わっている部分が多く，複数のイベントを持っている．現状の区分けとしては次の通り：

- BossStatus
  - Bossの状態
- BossDamageResult
  - Bossの1回のダメージ処理の結果
- BossHitEvents
  - BossのCollision処理の結果
- BossEvents
  - 更新処理でBossがどのように変化するか
- GameplayTickEvents
  - ゲーム全体の状態

#### ボスの状態とUpdatePipelineの更新について

ゲームクリア時は各種の演出等を実施し，次ステージへの遷移等を行うため更新処理を制限する．次のような更新を想定している：

| 処理 | Normal | Fighting | Defeating | Cleared |
| :---: | :---: | :---: | :---: | :---: |
| Player | ○ | ○ | × | × |
| PlayerWeapon | ○ | ○ | × | × |
| Enemy | ○ | ○ | × | × |
| Projectile | ○ | ○ | × | × |
| Collision | ○ | ○ | × | × |
| Bomb | ○ | ○ | × | × |
| Boss | 必要時 | ○ | **演出タイマーのみ** | × |
| StageClearタイマー | × | × | × | ○ |
| 描画 | ○ | ○ | ○ | ○ |

### 2026/10/29

#### ステージクリア演出

ステージクリア演出を実装した．当初は既存の仕組みへ乗せるために当初はApplicationに強引に実装していた：

```cpp
// ゲームUI用フォント(ステージクリアテキストなど)
ui_font_ = TTF_OpenFont(
    "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
    48
);
...
// ステージクリアテキスト(プレイフィールド中央に重ねて表示)
const auto& phase = update_pipeline_.GetStagePhase();
if(phase.stage_state == StageStatement::Cleared && ui_font_){
    stage_clear_text_.Update(
        renderer.Get(),
        ui_font_,
        "STAGE CLEAR",
        {255, 255, 128, 255}
    );
    // プレイフィールド(640x720)中央付近: LiberationMono 48pt "STAGE CLEAR" ≈ 330x55px
    stage_clear_text_.Render(155, 330);
}
```

もちろん「STAGE CLEAR」の文字列を表示する責務は，Applicationの埒外である．
簡易的な実装では問題ないが，ゲーム中の文字列描画処理をApplicationに乗せておくと，後々の改修にコストがかかると考え`GameTextOverlay`を実装した．

#### GameTextOverlayについて

`DebugOverlay`のシステムを踏襲し，当該システムにフォントを持ってもらう方針にしている．
当初はフォントの読み込みをコンストラクタで実装していたが，文字列描画処理をRenderPipelineに乗せる都合上，デフォルトコンストラクタでインスタンス化→フォントの読み込みという手順に沿うことが自然であると考えた．
そのため，Load()をクラスを使用する前に呼び出す．

```cpp
#ifndef ZIMOVKA_RENDERING_OVERLAY_GAMETEXTOVERLAY_HPP_
#define ZIMOVKA_RENDERING_OVERLAY_GAMETEXTOVERLAY_HPP_

#include <string>

#include <SDL2/SDL_ttf.h>

#include "zimovka/rendering/overlay/GameTextOverlayViewModel.hpp"
#include "zimovka/rendering/texture/TextTexture.hpp"

namespace zimovka{
/**
 * @brief 主にプレイフィールドに文字を描画するためのクラス
 * 
 */
class GameTextOverlay{
private:
    // fontはこのクラスが所有するので開放する義務を負う
    SDL_Renderer* renderer_ = nullptr;  // 所有しない
    TTF_Font*     font_     = nullptr;  // 所有する

    TextTexture overlay_text_;
public:
    // RenderPipelineで所有するのでデフォルトコンストラクタ
    GameTextOverlay() = default;    
    ~GameTextOverlay();

    // TTF_Font所有の関係でコピー禁止
    GameTextOverlay(const GameTextOverlay&) = delete;
    GameTextOverlay& operator=(const GameTextOverlay&) = delete;

    // フォント等読み込み
    void Load(
        SDL_Renderer* renderer, 
        const std::string& font_path, 
        int font_size
    );
    // 更新関数(TextTexture.Update()の戻り値に従う)
    bool Update(GameTextOverlayViewModel& model);
    // 描画関数
    void Render() const;
    // TTF_Fontが有効化
    bool IsLoaded() const noexcept{
        return font_ != nullptr;
    }

};
} // namespace zimovka

#endif  // ZIMOVKA_RENDERING_OVERLAY_GAMETEXTOVERLAY_HPP_

```

#### コアダンプの発生

GameTextOverlayを実装し組み込んだ際に，「STAGE CLEAR」表示後にESCキー押下でゲームを終了した際に，コアダンプが発生した．
クラッシュダンプの解析の前にGameTextOverlay関係の処理を追いかけた結果，原因が判明した．

理由としては，SDL_TTFのライフタイムの不一致である．SDLのライブラリ関係は`SdlContext`で管理している．
ただ`SdlContext`はApplication::Run()のローカル変数で管理しており，Run()の終了後にSDLのリソースがRAIIに準じて解放される：

```text
Application::Run()内ローカル変数(LIFO順に破棄)：
SdlContext sdl            ← 最後に破棄: TTF_Quit()が呼ばれる
        ↓
Window window
        ↓
Renderer renderer
        ↓
DebugOverlay debug_overlay ← 最初に破棄: TTF_CloseFont()が完了(TTFまだ生きている)
```

しかしGameTextOverlayはRenderPipelineのメンバ変数でtext_overlay_を持っている．このため，Applicationの終了時にGameTextOverlay::~GameTextOverlay()が呼ばれる．
このときにTTF_CloseFont()を呼ぶのだが，SDL_TTFが解放されているためクラッシュとなる：

```text
Application::Run()返却後、Applicationのメンバが破棄: 
  RenderPipeline render_pipeline_
    └─ GameTextOverlay text_overlay_
         └─ ~GameTextOverlay() → TTF_CloseFont(font_)←クラッシュ(TTFがすでに解放されているため)
```

DebugOverlayはApplication::Run()のローカル変数であるためRun()終了時にSdlContextより早く解放され安全である．

#### 対処方法

`SdlContext`をメンバ変数で最初に宣言し，Application終了時の最後に解放されるようにした：

```cpp
class Application{
...
private:
    // SDLサブシステム(最初に初期化・最後に破棄することで全SDLリソースより長生きする)
    SdlContext sdl_context_;
    // メインゲームループ制御
    bool running_ = true;
    // 更新順序管理(サブシステムを所有する)
    UpdatePipeline update_pipeline_;
    // 描画順序管理
    RenderPipeline render_pipeline_;
    // 入力
    InputSystem input_system_;
    // 入力記録
    RunRecorder run_recorder_;
    // デバッグ情報
    DebugStats debug_stats_;
    // デバッグ統計の累積(0.25s毎にflushして平均・最大値を計算)
    DebugAccumulator debug_acc_;
```

### 2026/11/03

#### ボスの攻撃パターンについて

ボスの攻撃パターンを増やして戦いがいのあるボスにする．
現状は次のようなenumがある：

```cpp
enum class BossAttackStep : std::int8_t{
    AimedPressure,
    SpecialWarning,
    CircleBarrage,
    Recovery
};
```

次のような意味をもたせて戦闘を切り替える：

| 攻撃状態 | 遷移時間 | Bossの行動 | 想定するPlayerの行動 |
| ---- | ---- | ---- | ---- |
| AimedPressure | 180tick | 自機狙い弾を複数回発射 | 移動して避ける，避けられない場合は相殺 |
| SpecialWarning | 90tick | 発射を停止し，形態移行演出を表示 | リロード，自機位置の調整 |
| CircleBarrage | 180tick | 全方向弾を複数回発射 | 回避，相殺，ボムを使って弾を避け，隙間を縫って攻撃 |
| Recovery | 75tick | 激しい攻撃の停止，休憩 | リロードや集中攻撃を実施 |

### 2026/11/14

#### ボスの行動パターン

Bossの出現〜撃破までの状態遷移を考える．基本的な構造は次のようにする：

- Inactive
  - ボスは活動していない
- Entering
  - ボスの登場※演出などを行うフェーズ
- Fighting
  - ボスと戦う主となるフェーズ(以下は行動パターンの例)
  - Phase1：Normal1
    - AimedPressure
      - 自機狙い
    - CircleBarrage
      - 全包囲弾(バラマキ)
    - Recovery
      - 体制の立て直し(最初の行動パターンへ戻るイメージ)
    - Phase2：Spell1
      - SpecialWarning
        - ボス必殺技宣言
      - BossSpell1
        - 必殺技
      - Recovery(Spellの突破)
        - Phaseの遷移など
    - Phase3：Normal2
      - ......
- Defeating
  - ボスの敗北※演出などを行うフェーズ

基本的には通常攻撃→必殺技を繰り返す．通常攻撃もフェーズによって行動パターンを変化させなければならない．また，最終段階ではSpell→Spellという遷移もある．

### 2026/11/17

#### ボスのフェーズと移動

Bossの行動パターンのフェーズ管理を導入し，ボスの移動も実装した．
その過程で，BossSystem::TakeDamage()などAPIの引数を変更したため，改修範囲が広範囲に及んでいる．

要点としては次のとおり：

- BossPhaseDef
  - ボスの通常→必殺技のようなメリハリある行動パターンを表現できるようにした構造体
  - フェース単位でmax_hpなどを持てるので，必殺技別の行動や演出がやりやすい
  - フェーズ管理のインデックスによる複雑性の増加
- BossMovementDef
  - ボスの移動の定義
    - スクリプトによる固定移動のサポート
    - ランダム移動もサポート
  - 移動は宣言形式で，移動開始時のplayer_positionを参照し移動中は参照しないようにしている
  - プレイヤー位置の参照をする移動もあるため，BossSystemとplayer_positionの依存度が上がった
  - イージング(指数関数的に早く移動する感じ)はまだ

現状すぐに思いつく課題としては次の3点：

- BossSystemとPlayerとの依存度
  - 移動でplayer_positionを参照する都合上APIでplayer_positionを度々渡す
  - Vec2の値を渡しており依存度は低め，現状問題なし
- BossSystemとRNG
  - BossSystemはRNGを持たず，ゲームから渡される
  - この設計が決定性や拡張性に影響を及ぼさないか未知数
    - ゲームで1つ管理しているRNGを使用するため，問題ないか
- EnemyとBossの実装の差
  - Bossはだいぶ細かく制御できる一方で，Enemyの簡素さが目立つ
  - 弾幕パターンとEnemyの種類を増やす塩梅に悩む
    - 現状は許容
    - 動きは単純でも射撃のパターンで差別化が容易と思われる．

### 2026/11/21

#### BossのTakeDamage

BossSystem::TakeDamage()がChangePhase()を持っていたのでplayer_positionやrngを持っていた．しかし引数を増やした際の影響やposition/rngの入口を絞るべく，BossSytem::UpdateTicks()に集約し，TakeDamage()はChangePhaseを呼び出すためにフラグを立てる役割を持たせた(フェーズ遷移を予約するイメージ)．

契約としてはこんな感じになる：

```text
Fighting
    │
    ├── 通常ダメージ
    │      └── Damaged
    │
    ├── 中間フェーズ終了
    │      ├── PhaseComplete
    │      └── phase_transition_pending = true
    │
    └── 最終フェーズ終了
           ├── Destroyed
           └── Defeatingへ
```

なお，現状の仕様はボスフェーズ遷移時はプレイヤーは被弾する，ボスの撃破時は被弾を避ける(Bombの処理を呼ばない)としている．

### 2026/11/24

#### ゲーム全体の状態管理

GameScreenを導入し，ゲームの状態範囲を管理するfeatureを始めた．GameScreenはステージの状態を管理するのではなく，ゲームの実行状態を表す．すなわち画面の状態であると言える．

最初は次のようなゲームの流れを完成させることを目的に，実装を進める：

```text
アプリケーション起動
    ↓
Title
    │
    │ Start入力
    ↓
Playing
    │
    ├── Stage1 Normal
    │
    ├── Stage1 Boss
    │
    └── Stage1 Cleared
           │
           │ stage_clear_finished
           ↓
# 実装はここまで
    ├── Stage2 Normal
    │
    ├── Stage2 Boss
    │
    └── Stage2 Cleared
    ...
    └── Stage6 Cleared
Result
    │
    ├── Retry → Stage 1から再実行
    │
    └── Quit  → アプリケーション終了
```

Playing以外ではtickを進めない．Retry時はUpdatePipeline::StartRun()を呼び直すイメージで進める．

#### Replayはいつ終わるのか

zimovkaはリプレイ機能を持つので，どこまで再現するかを決めておかないといけない．リプレイの記録の開始はやはりUpdatePipeline::StartRun()がわかりやすい．
ただいつ記録を終えるのかが現在は曖昧である．

ここでは次の契約で進めることにする：

```text
TitleでStart
    ↓
StartRun(seed)←入力記録開始
    ↓
Stage 1をプレイ
    ↓
Boss撃破
    ↓
StageClear
    ↓
stage_clear_finished←入力記録終了
    ↓
Result(ここは記録しない)
```

要するにゲームプレイ部分のみ記録し，メニューの操作などゲームプレイではないところは記録しない，ということである．

### 2026/11/26

#### Applicationの状態のテストについて

テストはしない．理由としてはRun()にゲームロジックが集中しており，Google testでユニットテストが難しいため．また状態遷移自体は単純でありゲームプレイテストで確認が十分に可能かつ，各サブシステムはテストしている．

そのため，テストはせずに手動プレイで確認する方針で現時点は進める．

### 2026/11/29

#### Playerのリスポーンについて

状態遷移の契約は次の通り定めている．Bombによる無敵，被弾による無敵が混在しており，適宜整理する必要がある：

```text
被弾確定
    ↓
残機を1減らす
    ↓
残機あり
    ↓
StartSpawn()
    ↓
60tickのリスポーン演出
    │
    │ 通常移動なし(約1秒)
    │ 通常移動可能
    │ 当たり判定なし
    │ 射撃あり
    │ ボムあり
    ↓
リスポーン完了
    ↓
通常移動・射撃を再開
    │
    │ 残り120tickの無敵時間
    ↓
通常の戦闘状態へ
```

リスポーン演出中は次のような状態を維持したい：

- 移動は少しだけ演出上強制する
- 射撃可能
- 当たり判定なし(無敵)
- ボム可能
  - ボムは要調整
  - 喰らいボムを狙ってミスで消費してしまうなら止めたい

### 2026/11/30

#### Playerの無敵状態の管理が2つある件について

現状，BombSystemが管理する無敵時間と，Playerが持っている無敵時間の2種類がある．しかしそれらを統合する必要はないと考えている．理由としては，統合するとPlayerをBombSystemが管理するために参照する必要があり，依存度が上がることが挙げられる．

また，無敵状態の発生要因が明確に分かれており，ボムを使ったときの無敵時間と被弾時の無敵時間は全く別のものであり双方に影響しない．そのため，現状は影響がないとして許容する．ただし，将来的に次のような要素を実装する場合は，汎用的な状態管理システムを導入する必要があると認識している：

- アイテムによる無敵：第3の無敵時間
- 近接攻撃時の一時的な無敵：攻撃状態，被弾判定が複雑
  - 無敵時間のタイマーが重なる
- 無敵時間内の点滅演出
  - どのタイマーを参照するかが曖昧になる

### 2026/12/04

#### PlayerとWeaponについて

```cpp
/**
 * @brief Player更新前の状態確認
 * 
 * スポーン中は
 * - UpdatePlayer()で移動不可
 * - was_spawningで射撃不可
 * にしてスポーン演出tick完了→次tickで再開できるようにしている
 * ※was_sapawningがないと1tickずれてweaponが発射できてしまう
 */
const bool was_spawning = player_system_.IsSpawning();
UpdatePlayer(dt, input);
// リスポーン演出中は発射しない
if(!was_spawning){
    events.weapon = UpdateWeapons(input);
}
```

こうしているのは，

1. リスポーン演出中
2. 60tickまでプレイヤーは動けていない
3. UpdatePlayerが完了していてスポーン演出が完了
4. Playerの状態が変わった後なのでWeaponが打てる(60tick目)
5. 61tick目でPlayerが動ける

このように，演出の切れ間でPlayer関係のシステムの状態が一致しないため，was_spawningを導入している．

#### StageConfigの導入

これまでステージの設定(UpdatePipelineの設定)は，Stage1の設定に依存していたため，依存を分離させるためにStageConfigを導入した：

```cpp
#ifndef ZIMOVKA_STAGES_STAGECONFIG_HPP_
#define ZIMOVKA_STAGES_STAGECONFIG_HPP_

#include <cstdint>
#include <span>

#include "zimovka/events/EnemySpawnEvent.hpp"

namespace zimovka{

/**
 * @brief ステージ動作のパラメータセット
 *
 * UpdatePipeline::StartRun()に渡す想定
 * ボス出現タイミング・クリア演出長・敵スポーンイベント列をステージ毎に変えられる
 * spawn_eventsが参照する配列はStartRun()の呼び出し期間中のみ有効であればよい
 * 呼び出し後はspawn_eventsをEnemySpawnerへ渡して保持される
 */
struct StageConfig{
    std::uint64_t boss_spawn_tick;
    std::uint64_t stage_clear_duration_ticks;
    std::span<const EnemySpawnEvent> spawn_events;
};

}   // namespace zimovka

#endif  // ZIMOVKA_STAGES_STAGECONFIG_HPP_

```

Application〜StartRunまで次のような順序になる：

```text
Application
↓
Stage1::MakeConfig()
↓
StageConfig
↓
UpdatePipeline::StartRun()
↓    
EnemySpawner
Boss出現タイミング
StageClear演出時間
```

### 2026/12/06

#### EnemySpawnerのスポーンイベント所有権

StageConfig::spawn_eventsは`std::span<const EnemySpawnEvent>`であり，UpdatePipeline::StartRun()内でEnemySpawnerへ渡している．
元の設計ではEnemySpawnerがこのspanをそのままstd::spanとして保持している：

```cpp
// 旧: viewとして保持(ライフタイム責任が呼び出し元にある)
class EnemySpawner {
    std::span<const EnemySpawnEvent> events_;
    // ...
    EnemySpawner(std::span<const EnemySpawnEvent> events)
        : events_{events}  // シャローコピー(同じ参照元をみるコピー)
    {}
};
```

EnemySpawnerはUpdatePipelineのメンバとして，ステージ実行中ずっと events_を参照し続ける．
一方StageConfig.hppで渡す元の配列が，関数終了後に破棄されるようなコードを書いてしまうと**ダングリングポインタ**になる．

なぜこれまで問題が出なかったか：

現状のStage1::PROTOTYPE_EVENTSやHitStage::EVENTSはすべてinline constexpr staticで宣言されており，インライン展開されていたため実害は出ていなかったが，設計として潜在的なバグを抱えていた状態だったということである．

対処方法：

EnemySpawnerのメンバを`std::vector<EnemySpawnEvent>`に変更し，コンストラクタでディープコピーするようにした：

```cpp
// 新: vectorでディープコピーし所有権をEnemySpawnerが持つ
class EnemySpawner {
    std::vector<EnemySpawnEvent> events_;
    // ...
    EnemySpawner(std::span<const EnemySpawnEvent> events)
        : events_(events.begin(), events.end())  // deepコピー
    {}
};
```

これにより，呼び出し元の配列ライフタイムに依存しなくなった．

コストは問題ないか：

ヒープアロケーションは`StartRun()`時の1回だけ．ゲームの固定ループ(UpdateTick)では発生しないたゲームのパフォーマンスには影響しないと考えられる．

### 2026/12/09

#### 武器への有限弾薬の導入

無限にリロードできなくなる代わりに，敵ドロップで弾を補充する想定．
リロードできる条件をはっきりさせないといけない．

リロードできる状態：

- 装弾数が最大値未満
- 予備弾薬が1発以上ある
- リロード中ではない

### 2026/12/11

#### HUDのステートフル化

HudRenderはこれまで図形による残機表示などを行っており，UpdatePipelineから受け取った描画用のデータを描画するだけのシステムであり，ステートレスだった．
しかし有限弾薬を導入したことで，残弾表示を行うためにTextTextureを導入した．そのためキャッシュの状態を持つステートフルな状態になった．描画自体はViewModelを受け取って描画するだけ，ゲームプレイへ関与しないという仕組みを貫くが，状態を保持するようになっている点には注意する．

#### ゲームの状態を詳しく評価する

ゲームプレイの統計を記録するように，`feature/reserve-ammo-protptype`の次かその次のfeatureで，ゲームプレイの統計情報を管理するようにする．現在もDebug用のテキストを表示する仕組みはあるが，Phase0のときのもので表示するデータが不足している．

プレイヤーの行動やなどキー入力なども記録して，弾薬の表示や被弾などの情報を記録できるようにする．これによって導入した仕組みによってゲームの難易度がどうなったのか，定量的に確認できるようにしたい．
当然ながらゲームの処理などの情報は引き続き収集する．

### 2026/12/15

#### C++でCSVファイル保存

RunStatisticsの実装でゲーム中の記録をCSVで保存することにした．そのため，ファイルを保存する処理を実装した．

`OutputStatsCsv()`を呼び出す際にファイルパスを指定する．このとき，同じファイル名では都度中身が上書きされる．しかしファイル名を返るたびにコンパイルするのは大変なので，日付を付加するようにしている．

```cpp
/**
 * @brief Application::Run()終了時に呼び出して統計情報を吐き出す
 * 
 */
bool RunStatisticsCollector::OutputStatsCsv(const std::string& csv_path_str){
    // 引数チェック
    // parent_path()で1つ上のディレクトリパスまでを取得している
    const std::filesystem::path csv_path = csv_path_str;
    const std::filesystem::path parent = csv_path.parent_path();
    // ディレクトリの存在確認→なかったらエラーを標準出力へ吐き出す
    if(!std::filesystem::exists(parent)){
        std::cerr << "The CSV path for statistical output is invalid. \n";
        return false;
    }
    // ファイル名に日時を付加
    // 拡張子抜き文字列ファイル名(stem)
    const std::string stem_str = csv_path.stem();
    const auto now = std::chrono::system_clock::now();
    // ローカル日時に変換
    const auto local_time = std::chrono::system_clock::to_time_t(now);
    // タイムスタンプ→文字列
    // stringstreamは標準出力の操作で文字列を構成できる(<<で足していく感じ)
    std::stringstream ss;
    ss << stem_str << std::put_time(std::localtime(&local_time), "_%F_%H-%M-%S") << ".csv";
    // パス構成
    // ここでちょっとはまった→parent/ss.str()で親ディレクトリとくっつけないとだめ
    const std::filesystem::path output_file_path = parent / ss.str();
    // ファイル出力ストリーム宣言
    std::ofstream ofs(output_file_path, std::ios::binary);
    if(!ofs){
        std::cerr << "File streams is busy. \n";
        return false;
    }
    // ヘッダ構成
    // C++26の^^演算子を用いるとstructの要素名からヘッダを構成できるらしい
    ofs << "simulated_ticks,shoot_pressed,shots_fired,shot_spawn_failures,";
    ofs << "reload_started,reload_completed,confirmed_hits,ammo_exhaustion_count,";
    ofs << "ammo_exhausted_ticks,magazine_ammo,reserve_ammo\n";
    // stats_の中身を吐き出す
    ofs << stats_ << '\n';
    
    return ofs.good();
}
```

#### C++26の^^演算子について

今回，CSVファイルのヘッダを構成する際にofsへ列挙して記述しているが，これはヘッダを増やすためにファイルを触らないといけない(回避方法は無いこともないが)．

最近採択されたC++26のtemplate forと^^演算子を用いると，次のようにかけると思われる：

```cpp
#include <meta>

template<typename S>
std::string MakeCsvHeader(){
    std::string result;
    bool first = true;
    // ^^SでS型のreflection infoを取得できる
    // nonstatic_data_menbers_of()で全非静的メンバを列挙できる
    template for(constexpr auto m : std::meta::nonstatic_data_members_of(^^S)){
        if(!first){
            result += ', ';
        }
        // identifier_of()を用いて，フィールド名をstring_viewで取得する
        result += std::meta::identifier_of(m);
        first = false;
    }
    return result;
}
// 使用するとき
ofs << MakeCsvHeader<RunStatistics>() << '\n';
```

Reflectionを用いると，ヘッダを追加した際など，手動更新・データの一致の目視確認を自動で追従・保証できるため，なかなか便利な機能であると感じた．

余談だが，^^演算子を使うときは`typename S`と書くと猫のしっぽみたい(^^S)で素敵だとおもう．
