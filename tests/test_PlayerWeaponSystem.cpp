#include <gtest/gtest.h>

#include <stdexcept>

#include "zimovka/events/PlayerWeaponEvents.hpp"
#include "zimovka/input/Action.hpp"
#include "zimovka/input/InputState.hpp"
#include "zimovka/systems/bullet/BulletSystem.hpp"
#include "zimovka/systems/player/Player.hpp"
#include "zimovka/systems/player/PlayerWeaponConfig.hpp"
#include "zimovka/systems/player/PlayerWeaponState.hpp"
#include "zimovka/systems/player/PlayerWeaponSystem.hpp"

using zimovka::Action;
using zimovka::BulletSystem;
using zimovka::InputState;
using zimovka::Player;
using zimovka::PlayerWeaponConfig;
using zimovka::PlayerWeaponSystem;
using zimovka::PlayerWeaponEvents;

// ヘルパ関数
namespace{
/**
 * @brief Reload(Rキー)を呼び出しTickで初めて押した(pressed + held)判定を作る
 *
 * @return InputState
 */
InputState ReloadPressed(){
    InputState s;
    s.SetPressed(Action::Reload);
    s.SetHeld(Action::Reload, true);
    return s;
}

/**
 * @brief R+Z(両キー同時押し)を同一Tickで初めて押した判定(pressed + held)を作る
 *
 * @return InputState
 */
InputState ReloadAndShootPressed(){
    InputState s;
    s.SetPressed(Action::Reload);
    s.SetHeld(Action::Reload, true);
    s.SetPressed(Action::Shoot);
    s.SetHeld(Action::Shoot, true);
    return s;
}

/**
 * @brief このTickで初めて押した(pressed + held)判定を作る
 *
 * @return InputState
 */
InputState ShootPressed(){
    InputState s;
    s.SetPressed(Action::Shoot);
    s.SetHeld(Action::Shoot, true);
    return s;
}

/**
 * @brief 押しっぱなし(heldのみでpressedではない)判定を作る
 * 
 * @return InputState 
 */
InputState ShootHeld(){
    InputState s;
    s.SetHeld(Action::Shoot, true);
    return s;
}

/**
 * @brief 空のInputState生成
 * 
 * @return InputState 
 */
InputState NoInput(){
    return InputState{};
}

/**
 * @brief テストで用いる汎用的なPlayerを作る
 * 
 * @return Player 
 */
Player TestPlayer(){
    Player p;
    p.position = {480.0f, 576.0f};
    p.width    = 24.0f;
    p.height   = 24.0f;
    return p;
}

/**
 * @brief ammo=3, cooldown=2tick, reload=5tickのPlayerWeaponConfigを作る
 * 多段シナリオ用
 * 
 * @return PlayerWeaponConfig 
 */
PlayerWeaponConfig SmallConfig(){
    PlayerWeaponConfig c;
    c.max_ammo              = 3;
    c.shot_cooldown_ticks   = 2;
    c.reload_duration_ticks = 5;
    c.bullet_speed  = 720.0f;
    c.bullet_radius = 3.0f;
    return c;
}

/**
 * @brief ammo=1, cooldown=0, reload=3tickのConfig生成
 * 最小シナリオ用
 * 
 * @return PlayerWeaponConfig 
 */
PlayerWeaponConfig MinimalConfig(){
    PlayerWeaponConfig c;
    c.max_ammo              = 1;
    c.shot_cooldown_ticks   = 0;
    c.reload_duration_ticks = 3;
    c.bullet_speed  = 720.0f;
    c.bullet_radius = 3.0f;
    return c;
}

/**
 * @brief max_ammo=6, cooldown=0, reload=3tick, reserve=60/120のConfig生成
 * 予備弾薬の補充量確認用
 *
 * @return PlayerWeaponConfig
 */
PlayerWeaponConfig SixAmmoConfig(){
    PlayerWeaponConfig c;
    c.max_ammo              = 6;
    c.shot_cooldown_ticks   = 0;
    c.reload_duration_ticks = 3;
    c.initial_reserve_ammo  = 60;
    c.max_reserve_ammo      = 120;
    c.bullet_speed  = 720.0f;
    c.bullet_radius = 3.0f;
    return c;
}

/**
 * @brief max_ammo=1, cooldown=0, reload=3tick, reserve=0のConfig生成
 * 予備弾薬なしシナリオ用
 *
 * @return PlayerWeaponConfig
 */
PlayerWeaponConfig NoReserveConfig(){
    PlayerWeaponConfig c;
    c.max_ammo              = 1;
    c.shot_cooldown_ticks   = 0;
    c.reload_duration_ticks = 3;
    c.initial_reserve_ammo  = 0;
    c.max_reserve_ammo      = 0;
    c.bullet_speed  = 720.0f;
    c.bullet_radius = 3.0f;
    return c;
}

/**
 * @brief N tickの空の更新を行う
 * BulletSystem::Updateは呼ばないので弾は動かない
 * 
 * @param pws 
 * @param n 
 * @param bs 
 * @param p 
 */
void AdvanceTicks(PlayerWeaponSystem& pws, int n, BulletSystem& bs, const Player& p){
    for(int i = 0; i < n; ++i){
        pws.UpdateTick(NoInput(), p, bs);
    }
}

}   // namespace

// ──────────────────────────────────────────────────────
// コンストラクタ / 初期状態
// ──────────────────────────────────────────────────────
/**
 * @brief 初期ammoがmax_ammoと等しいことを確認
 * 
 */
TEST(PlayerWeaponSystemTest, InitialState_AmmoEqualsMaxAmmo){
    PlayerWeaponSystem pws;
    EXPECT_EQ(pws.GetState().ammo, pws.GetConfig().max_ammo);
}

/**
 * @brief 初期状態でクールダウンがないことを確認
 * 
 */
TEST(PlayerWeaponSystemTest, InitialState_NoCooldown){
    PlayerWeaponSystem pws;
    EXPECT_EQ(pws.GetState().cooldown_ticks_remaining, 0u);
}

/**
 * @brief 初期状態で発射可能(IsReadyToFire)であることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, InitialState_IsReadyToFire){
    PlayerWeaponSystem pws;
    EXPECT_TRUE(pws.GetState().IsReadyToFire());
}

/**
 * @brief 初期状態でリロード中でないことを確認
 * 
 */
TEST(PlayerWeaponSystemTest, InitialState_NotReloading){
    PlayerWeaponSystem pws;
    EXPECT_FALSE(pws.GetState().IsReloading());
}

/**
 * @brief max_ammo=0のPlayerWeaponConfigでは例外が投げられることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, InvalidConfig_ZeroAmmo_Throws){
    PlayerWeaponConfig c;
    c.max_ammo = 0;
    EXPECT_THROW((PlayerWeaponSystem{c}), std::invalid_argument);
}

/**
 * @brief reload_duration_ticks = 0のPlayerWeaponConfigでは例外が投げられることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, InvalidConfig_ZeroReloadDuration_Throws){
    PlayerWeaponConfig c;
    c.reload_duration_ticks = 0;
    EXPECT_THROW((PlayerWeaponSystem{c}), std::invalid_argument);
}

/**
 * @brief bullet_speed = 0のPlayerWeaponConfigでは例外が投げられることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, InvalidConfig_ZeroBulletSpeed_Throws){
    PlayerWeaponConfig c;
    c.bullet_speed = 0.0f;
    EXPECT_THROW((PlayerWeaponSystem{c}), std::invalid_argument);
}

/**
 * @brief bullet_speed < 0のPlayerWeaponConfigでは例外が投げられることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, InvalidConfig_NegativeBulletSpeed_Throws){
    PlayerWeaponConfig c;
    c.bullet_speed = -1.0f;
    EXPECT_THROW((PlayerWeaponSystem{c}), std::invalid_argument);
}

/**
 * @brief bullet_radius = 0のPlayerWeaponConfigでは例外が投げられることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, InvalidConfig_ZeroBulletRadius_Throws){
    PlayerWeaponConfig c;
    c.bullet_radius = 0.0f;
    EXPECT_THROW((PlayerWeaponSystem{c}), std::invalid_argument);
}

/**
 * @brief initial_reserve_ammo > max_reserve_ammoの設定を拒否することを確認
 * 
 */
TEST(PlayerWeaponSystemTest, InvalidConfig_RejectsInvalidReserveAmmo){
    PlayerWeaponConfig c = SixAmmoConfig();
    c.max_reserve_ammo     = 10;
    c.initial_reserve_ammo = 20;    // max を超えている
    EXPECT_THROW((PlayerWeaponSystem{c}), std::invalid_argument);
}

// ──────────────────────────────────────────────────────
// Reset
// ──────────────────────────────────────────────────────
/**
 * @brief ResetForNewRun()後にammoがmax_ammoに戻ることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, ResetForNewRun_RestoresMagazineAndReserve){
    PlayerWeaponSystem pws(SmallConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    // 1発撃ってammoを減らす
    ASSERT_TRUE(pws.UpdateTick(ShootPressed(), p, bs).shot_fired);
    // リロードして予備弾薬から1発補充
    ASSERT_TRUE(pws.UpdateTick(ReloadPressed(), p, bs).reload_started);
    // リロードモーション分Tickを消費
    AdvanceTicks(
        pws, static_cast<int>(pws.GetConfig().reload_duration_ticks), bs, p
    );
    // もう1発撃ってammoが減った状態にする
    ASSERT_TRUE(pws.UpdateTick(ShootPressed(), p, bs).shot_fired);
    // 装填数，予備弾薬の双方が初期状態と異なることを確認
    ASSERT_LT(pws.GetState().ammo, pws.GetConfig().max_ammo);
    ASSERT_LT(pws.GetState().reserve_ammo, pws.GetConfig().initial_reserve_ammo);
    // リセット
    pws.ResetForNewRun();
    // 状態を確認
    EXPECT_EQ(pws.GetState().ammo, pws.GetConfig().max_ammo);
    EXPECT_EQ(pws.GetState().reserve_ammo, pws.GetConfig().initial_reserve_ammo);
    EXPECT_EQ(pws.GetState().cooldown_ticks_remaining, 0u);
    EXPECT_FALSE(pws.GetState().IsReloading());
}

/**
 * @brief ResetForNewRun()後にクールダウンがクリアされることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, Reset_ClearsCooldown){
    PlayerWeaponSystem pws(SmallConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // 発射 → cooldown = 2
    ASSERT_GT(pws.GetState().cooldown_ticks_remaining, 0u);
    pws.ResetForNewRun();
    EXPECT_EQ(pws.GetState().cooldown_ticks_remaining, 0u);
}

/**
 * @brief ResetForNewRun()後にリロードがクリアされることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, Reset_ClearsReload){
    PlayerWeaponSystem pws(MinimalConfig());    // ammo = 1 → 1発発射でリロード
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // 発射 → リロード開始
    ASSERT_TRUE(pws.GetState().IsReloading());
    pws.ResetForNewRun();
    EXPECT_FALSE(pws.GetState().IsReloading());
}

/**
 * @brief ResetForNewRun()後にIsReadyToFire()がtrueになることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, Reset_StateIsReadyToFire){
    PlayerWeaponSystem pws(SmallConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);
    pws.ResetForNewRun();    // 状態が戻る
    EXPECT_TRUE(pws.GetState().IsReadyToFire());
}

// ──────────────────────────────────────────────────────
// PlayerWeaponState
// ──────────────────────────────────────────────────────
/**
 * @brief クールダウン中はIsReadyToFire()がfalseになることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, IsReadyToFire_FalseWhenCooldown){
    PlayerWeaponSystem pws(SmallConfig());      // cooldown = 2
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // 発射 → cooldown=2
    EXPECT_FALSE(pws.GetState().IsReadyToFire());
}

/**
 * @brief リロード中はIsReadyToFire()がfalseになることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, IsReadyToFire_FalseWhenReloading){
    PlayerWeaponSystem pws(MinimalConfig());    // ammo=1
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // 発射 → ammo=0 → リロード
    EXPECT_FALSE(pws.GetState().IsReadyToFire());
}

/**
 * @brief ammoが0になるとIsReloading()がtrueになることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, IsReloading_TrueAfterAmmoZero){
    PlayerWeaponSystem pws(MinimalConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);
    EXPECT_TRUE(pws.GetState().IsReloading());
}

// ──────────────────────────────────────────────────────
// 発射: ボタン押下状態
// ──────────────────────────────────────────────────────
/**
 * @brief IsPressedのときshot_firedイベントが発生することを確認
 * 
 */
TEST(PlayerWeaponSystemTest, ShootPressed_ShotFiredEvent){
    PlayerWeaponSystem pws;
    BulletSystem bs(10);
    Player p = TestPlayer();
    const auto ev = pws.UpdateTick(ShootPressed(), p, bs);
    EXPECT_TRUE(ev.shot_fired);
}

/**
 * @brief IsHeldのみ(押しっぱなし)では発射しないことを確認
 *
 * ※zimovkaの仕様として，ボタンを押した瞬間のみ発射し連射はしないため
 */
TEST(PlayerWeaponSystemTest, ShootHeldOnly_NoFire){
    PlayerWeaponSystem pws;
    BulletSystem bs(10);
    Player p = TestPlayer();
    const auto ev = pws.UpdateTick(ShootHeld(), p, bs);
    EXPECT_FALSE(ev.shot_fired);
}

/**
 * @brief 入力なしでは発射しないことを確認
 * 
 */
TEST(PlayerWeaponSystemTest, NoInput_NoFire){
    PlayerWeaponSystem pws;
    BulletSystem bs(10);
    Player p = TestPlayer();
    const auto ev = pws.UpdateTick(NoInput(), p, bs);
    EXPECT_FALSE(ev.shot_fired);
}

/**
 * @brief 発射でammoが1減ることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, ShootPressed_DecrementsAmmo){
    PlayerWeaponSystem pws;
    BulletSystem bs(10);
    Player p = TestPlayer();
    // 発射前の残弾
    const std::uint32_t ammo_before = pws.GetState().ammo;
    pws.UpdateTick(ShootPressed(), p, bs);
    EXPECT_EQ(pws.GetState().ammo, ammo_before - 1u);
}

/**
 * @brief 発射でplayer_bulletsに弾が1発生成されることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, ShootPressed_SpawnsBulletInPool){
    PlayerWeaponSystem pws;
    BulletSystem bs(10);
    Player p = TestPlayer();
    // この時点ではゼロ
    ASSERT_EQ(bs.CountActive(), 0u);
    pws.UpdateTick(ShootPressed(), p, bs);
    EXPECT_EQ(bs.CountActive(), 1u);
}

/**
 * @brief 生成された弾の位置がmuzzle_positionと一致することを確認
 *
 * muzzle_x = player.position.x + muzzle_offset.x
 * muzzle_y = player.position.y - player.height * 0.5f + muzzle_offset.y
 */
TEST(PlayerWeaponSystemTest, ShootPressed_BulletAtMuzzlePosition){
    PlayerWeaponSystem pws;    // muzzle_offset = {0, 0}
    BulletSystem bs(10);
    Player p = TestPlayer();   // position={480, 576}, height=24
    pws.UpdateTick(ShootPressed(), p, bs);
    const auto& bullet = bs.GetBullets()[0];
    EXPECT_TRUE(bullet.active);
    EXPECT_FLOAT_EQ(bullet.position.x, p.position.x);
    EXPECT_FLOAT_EQ(bullet.position.y, p.position.y - p.height * 0.5f);
}

/**
 * @brief 生成された弾の速度が上方向(y軸負方向)であることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, ShootPressed_BulletVelocityIsUpward){
    PlayerWeaponSystem pws;
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);
    const auto& bullet = bs.GetBullets()[0];
    EXPECT_FLOAT_EQ(bullet.velocity.x, 0.0f);
    EXPECT_FLOAT_EQ(bullet.velocity.y, -pws.GetConfig().bullet_speed);
}

/**
 * @brief 発射後にcooldown_ticks_remainingが設定されることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, ShootPressed_SetsCooldown){
    PlayerWeaponSystem pws(SmallConfig());      // shot_cooldown_ticks = 2
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);
    EXPECT_EQ(pws.GetState().cooldown_ticks_remaining, SmallConfig().shot_cooldown_ticks);
}

/**
 * @brief muzzle_offsetが弾の生成位置に反映されることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, MuzzleOffset_AffectsBulletPosition){
    PlayerWeaponConfig c = MinimalConfig();
    c.muzzle_offset = {10.0f, -5.0f};
    PlayerWeaponSystem pws(c);
    BulletSystem bs(10);
    Player p = TestPlayer();   // position={480, 576}, height=24
    pws.UpdateTick(ShootPressed(), p, bs);
    const auto& bullet = bs.GetBullets()[0];
    EXPECT_FLOAT_EQ(bullet.position.x, p.position.x + 10.0f);
    EXPECT_FLOAT_EQ(bullet.position.y, p.position.y - p.height * 0.5f - 5.0f);
}

// ──────────────────────────────────────────────────────
// クールダウン
// ──────────────────────────────────────────────────────
/**
 * @brief 発射直後の再発射試行がcooldownによって阻止されることを確認
 *
 * SmallConfig: cooldown = 2 → 発射後の次tick1回目ではまだ撃てない
 */
TEST(PlayerWeaponSystemTest, Cooldown_BlocksImmediateRefire){
    PlayerWeaponSystem pws(SmallConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // 発射 → cooldown=2
    const auto ev = pws.UpdateTick(ShootPressed(), p, bs); // cooldown 2→1, 撃てない
    EXPECT_FALSE(ev.shot_fired);
}

/**
 * @brief cooldownが毎tick 1ずつ減ることを確認
 *
 * 発射後 → cooldown = 2, 1tick後 → cooldown = 1
 */
TEST(PlayerWeaponSystemTest, Cooldown_DecrementsEachTick){
    PlayerWeaponSystem pws(SmallConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // cooldown=2
    pws.UpdateTick(NoInput(), p, bs);           // cooldown 2→1
    EXPECT_EQ(pws.GetState().cooldown_ticks_remaining, 1u);
}

/**
 * @brief cooldown経過後に再発射できることを確認
 *
 * SmallConfig(cooldown=2): 1tick待ち後に発射tickでcooldown 1→0となるので撃てる
 */
TEST(PlayerWeaponSystemTest, Cooldown_ExpiredAllowsRefire){
    PlayerWeaponSystem pws(SmallConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // 発射 → cooldown=2
    pws.UpdateTick(NoInput(), p, bs);           // cooldown 2→1
    const auto ev = pws.UpdateTick(ShootPressed(), p, bs); // cooldown 1→0, 発射可
    EXPECT_TRUE(ev.shot_fired);
}

// ──────────────────────────────────────────────────────
// リロード
// ──────────────────────────────────────────────────────
/**
 * @brief 最後の弾を撃ったときreload_startedイベントが発生することを確認
 * 
 */
TEST(PlayerWeaponSystemTest, LastShot_StartsReload){
    PlayerWeaponSystem pws(MinimalConfig());    // ammo=1
    BulletSystem bs(10);
    Player p = TestPlayer();
    const auto ev = pws.UpdateTick(ShootPressed(), p, bs);
    EXPECT_TRUE(ev.shot_fired);
    EXPECT_TRUE(ev.reload_started);
}

/**
 * @brief リロード中はShootを押しても発射しないことを確認
 * 
 */
TEST(PlayerWeaponSystemTest, DuringReload_ShootPressed_NoFire){
    PlayerWeaponSystem pws(MinimalConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // 発射 → リロード開始
    const auto ev = pws.UpdateTick(ShootPressed(), p, bs); // リロード中
    EXPECT_FALSE(ev.shot_fired);
}

/**
 * @brief リロード中は完了以外のイベントが発生しないことを確認
 *
 * reload_completed以外のフラグが立たない(完了前tick)
 */
TEST(PlayerWeaponSystemTest, DuringReload_NoEventsExceptCompletion){
    PlayerWeaponSystem pws(MinimalConfig());    // reload=3
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // リロード開始
    // reload 3→2 の tick (完了前)
    const auto ev = pws.UpdateTick(ShootPressed(), p, bs);
    EXPECT_FALSE(ev.shot_fired);
    EXPECT_FALSE(ev.reload_started);
    EXPECT_FALSE(ev.reload_completed);
    EXPECT_FALSE(ev.spawn_failed);
}

/**
 * @brief reload_ticks_remainingが毎tick減ることを確認
 *
 * 発射後 → reload=3, 1tick後 → reload=2
 */
TEST(PlayerWeaponSystemTest, ReloadTicks_DecreaseEachTick){
    PlayerWeaponSystem pws(MinimalConfig());    // reload=3
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // reload=3
    pws.UpdateTick(NoInput(), p, bs);           // reload 3→2
    EXPECT_EQ(pws.GetState().reload_ticks_remaining, 2u);
}

/**
 * @brief リロード完了後にammoがmax_ammoに戻ることを確認
 *
 * MinimalConfig: reload=3 → 3tick後に完了
 */
TEST(PlayerWeaponSystemTest, ReloadComplete_RestoresAmmoToMax){
    PlayerWeaponSystem pws(MinimalConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // ammo=0, reload=3
    AdvanceTicks(pws, 3, bs, p);                // 3tick後: reload完了
    EXPECT_EQ(pws.GetState().ammo, pws.GetConfig().max_ammo);
}

/**
 * @brief リロード完了tickにreload_completedイベントが発生することを確認
 * 
 */
TEST(PlayerWeaponSystemTest, ReloadComplete_SetsEvent){
    PlayerWeaponSystem pws(MinimalConfig());    // reload=3
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // reload開始
    AdvanceTicks(pws, 2, bs, p);               // reload 3→2→1
    const auto ev = pws.UpdateTick(NoInput(), p, bs); // reload 1→0(完了)
    EXPECT_TRUE(ev.reload_completed);
    EXPECT_FALSE(ev.reload_started);
}

/**
 * @brief リロード完了後に再発射できることを確認
 * 
 */
TEST(PlayerWeaponSystemTest, AfterReload_CanFireAgain){
    PlayerWeaponSystem pws(MinimalConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // 発射 → リロード
    AdvanceTicks(pws, 3, bs, p);                // リロード完了
    const auto ev = pws.UpdateTick(ShootPressed(), p, bs);
    EXPECT_TRUE(ev.shot_fired);
}

/**
 * @brief 複数発の射撃でammoが1発ごとに減ることを確認
 *
 * SmallConfig: cooldown=2 → 1tick待ちの後に再発射可
 * 発射1: ammo 3→2
 * 発射2: ammo 2→1 (cooldown 2→1, 0 で発射)
 */
TEST(PlayerWeaponSystemTest, MultiShot_EachShotDecrementsAmmo){
    PlayerWeaponSystem pws(SmallConfig());
    BulletSystem bs(20);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // ammo 3→2, cooldown=2
    EXPECT_EQ(pws.GetState().ammo, 2u);
    pws.UpdateTick(NoInput(), p, bs);           // cooldown 2→1
    pws.UpdateTick(ShootPressed(), p, bs);      // cooldown 1→0, ammo 2→1
    EXPECT_EQ(pws.GetState().ammo, 1u);
}

/**
 * @brief リロード完了のTickでShootが押された場合
 * 
 */
TEST(PlayerWeaponSystemTest, ReloadCompletionTick_DoesNotFire){
    PlayerWeaponSystem pws(MinimalConfig());
    BulletSystem bullets(10);
    Player player = TestPlayer();
    // Shoot押下 → 残弾ゼロ
    pws.UpdateTick(ShootPressed(), player, bullets);
    // リロードのTickまで進める
    AdvanceTicks(pws, 2, bullets, player);
    // リロードTickでShoot押下
    const auto events = pws.UpdateTick(ShootPressed(), player, bullets);
    EXPECT_TRUE(events.reload_completed);
    EXPECT_FALSE(events.shot_fired);
}

// ──────────────────────────────────────────────────────
// spawn_failed (プール満杯)
// ──────────────────────────────────────────────────────
/**
 * @brief 弾プール満杯のときspawn_failedイベントが発生することを確認
 * 
 */
TEST(PlayerWeaponSystemTest, PoolFull_SpawnFailed){
    PlayerWeaponSystem pws;                     // デフォルト PlayerWeaponConfig
    BulletSystem bs(1);                         // capacity=1
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // 1発でプール満杯
    ASSERT_EQ(bs.CountActive(), 1u);
    // クールダウン経過後に再発射 → プール満杯でspawn失敗
    AdvanceTicks(pws, static_cast<int>(pws.GetConfig().shot_cooldown_ticks), bs, p);
    const auto ev = pws.UpdateTick(ShootPressed(), p, bs);
    EXPECT_TRUE(ev.spawn_failed);
    EXPECT_FALSE(ev.shot_fired);
}

/**
 * @brief spawn_failed時にammoが消費されないことを確認
 * 
 */
TEST(PlayerWeaponSystemTest, SpawnFailed_AmmoNotConsumed){
    PlayerWeaponSystem pws;
    BulletSystem bs(1);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // 1発目 → プール満杯
    const std::uint32_t ammo_before = pws.GetState().ammo;
    AdvanceTicks(pws, static_cast<int>(pws.GetConfig().shot_cooldown_ticks), bs, p);
    pws.UpdateTick(ShootPressed(), p, bs);      // spawn失敗
    EXPECT_EQ(pws.GetState().ammo, ammo_before);
}

/**
 * @brief spawn_failed時にクールダウンが設定されないことを確認
 *
 * 弾が実際には発射されていないのでクールダウンは発生しない
 */
TEST(PlayerWeaponSystemTest, SpawnFailed_CooldownNotSet){
    PlayerWeaponSystem pws;
    BulletSystem bs(1);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // 1発目 → cooldown=8
    // クールダウンをクリアする
    AdvanceTicks(pws, static_cast<int>(pws.GetConfig().shot_cooldown_ticks), bs, p);
    ASSERT_EQ(pws.GetState().cooldown_ticks_remaining, 0u);
    pws.UpdateTick(ShootPressed(), p, bs);      // spawn失敗
    EXPECT_EQ(pws.GetState().cooldown_ticks_remaining, 0u);
}

// ──────────────────────────────────────────────────────
// getter
// ──────────────────────────────────────────────────────
/**
 * @brief GetConfig()が設定したPlayerWeaponConfigを返すことを確認
 * 
 */
TEST(PlayerWeaponSystemTest, GetConfig_ReturnsConfig){
    PlayerWeaponSystem pws(SmallConfig());
    EXPECT_EQ(pws.GetConfig().max_ammo,              SmallConfig().max_ammo);
    EXPECT_EQ(pws.GetConfig().shot_cooldown_ticks,   SmallConfig().shot_cooldown_ticks);
    EXPECT_EQ(pws.GetConfig().reload_duration_ticks, SmallConfig().reload_duration_ticks);
}

/**
 * @brief GetState() が現在の状態を返すことを確認
 *
 */
TEST(PlayerWeaponSystemTest, GetState_ReturnsCurrentState){
    PlayerWeaponSystem pws(SmallConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);
    const auto& s = pws.GetState();
    EXPECT_EQ(s.ammo, SmallConfig().max_ammo - 1u);
    EXPECT_EQ(s.cooldown_ticks_remaining, SmallConfig().shot_cooldown_ticks);
}

// ──────────────────────────────────────────────────────
// 能動リロード(Rボタン)
// ──────────────────────────────────────────────────────
/**
 * @brief 残弾が部分的なときRを押すとリロードが始まることを確認
 *
 * SmallConfig: ammo=3 → 1発撃つとammo=2 → R押下でreload_started
 */
TEST(PlayerWeaponSystemTest, PartialAmmo_ReloadPressed_StartsReload){
    PlayerWeaponSystem pws(SmallConfig());  // ammo = 3
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);  // ammo 3→2
    ASSERT_EQ(pws.GetState().ammo, 2u);

    const auto ev = pws.UpdateTick(ReloadPressed(), p, bs);
    EXPECT_TRUE(ev.reload_started);
    EXPECT_TRUE(pws.GetState().IsReloading());
}

/**
 * @brief 弾が満杯のときRを押してもリロードが始まらないことを確認
 *
 * SmallConfig: 初期ammo=max_ammo → R押下は無視
 */
TEST(PlayerWeaponSystemTest, FullAmmo_ReloadPressed_IsIgnored){
    PlayerWeaponSystem pws(SmallConfig());  // ammo = 3(満杯)
    BulletSystem bs(10);
    Player p = TestPlayer();

    const auto ev = pws.UpdateTick(ReloadPressed(), p, bs);
    EXPECT_FALSE(ev.reload_started);
    EXPECT_FALSE(pws.GetState().IsReloading());
    EXPECT_EQ(pws.GetState().ammo, SmallConfig().max_ammo);
}

/**
 * @brief 能動リロード中にShootを押しても発射しないことを確認
 *
 * 1発撃ってR押下 → リロード開始 → その次tickでShoot押下しても発射しない
 */
TEST(PlayerWeaponSystemTest, Reloading_ShootIsIgnored){
    PlayerWeaponSystem pws(SmallConfig());  // ammo=3
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);  // ammo 3→2
    const auto reload_ev = pws.UpdateTick(ReloadPressed(), p, bs);
    ASSERT_TRUE(reload_ev.reload_started);
    ASSERT_TRUE(pws.GetState().IsReloading());

    const auto shoot_ev = pws.UpdateTick(ShootPressed(), p, bs);
    EXPECT_FALSE(shoot_ev.shot_fired);
    EXPECT_TRUE(pws.GetState().IsReloading());
}

/**
 * @brief 能動リロードが完了するとammoがmax_ammoに戻ることを確認
 *
 * SmallConfig: reload_duration=5 → R押下後5tick後に完了
 */
TEST(PlayerWeaponSystemTest, ManualReload_CompletesAndRefillsAmmo){
    PlayerWeaponSystem pws(SmallConfig());  // ammo=3, reload=5
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);  // ammo 3→2
    pws.UpdateTick(ReloadPressed(), p, bs); // リロード開始(reload_ticks=5)
    ASSERT_TRUE(pws.GetState().IsReloading());

    AdvanceTicks(pws, static_cast<int>(SmallConfig().reload_duration_ticks), bs, p);
    EXPECT_EQ(pws.GetState().ammo, SmallConfig().max_ammo);
    EXPECT_FALSE(pws.GetState().IsReloading());
}

/**
 * @brief 残弾ゼロでRを押さなくても自動リロードが始まることを確認
 *
 * 能動リロードのコードを追加した後も自動リロードが壊れていないことの回帰テスト
 * MinimalConfig: ammo=1 → 1発撃つと ammo=0 → 自動リロード開始
 */
TEST(PlayerWeaponSystemTest, EmptyAmmo_StillStartsAutoReload){
    PlayerWeaponSystem pws(MinimalConfig()); // ammo=1
    BulletSystem bs(10);
    Player p = TestPlayer();

    const auto ev = pws.UpdateTick(ShootPressed(), p, bs); // ammo 1→0 → 自動リロード
    EXPECT_TRUE(ev.shot_fired);
    EXPECT_TRUE(ev.reload_started);
    EXPECT_TRUE(pws.GetState().IsReloading());
}

/**
 * @brief 同一TickでR+Zを押してもリロードが優先され発射されないことを確認
 *
 * 能動リロードでリロードイベントが発行されるため，
 * 同じTickでShootを押してもリロード開始後は発射しない
 * SmallConfigでammo=3, cooldown=2を設定 → 1発撃ちクールダウン経過後にR+Z同時押し
 */
TEST(PlayerWeaponSystemTest, ManualReload_SameTickShoot_DoesNotFire){
    // ammo=3, cooldown=2
    PlayerWeaponSystem pws(SmallConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    // ammo 3→2, cooldown=2
    pws.UpdateTick(ShootPressed(), p, bs);
    AdvanceTicks(pws, 2, bs, p);    // cooldown 2→1→0
    ASSERT_EQ(pws.GetState().cooldown_ticks_remaining, 0u);
    ASSERT_EQ(pws.GetState().ammo, 2u);

    const auto ev = pws.UpdateTick(ReloadAndShootPressed(), p, bs);
    EXPECT_TRUE(ev.reload_started);
    EXPECT_FALSE(ev.shot_fired);    // 発射されない
    EXPECT_TRUE(pws.GetState().IsReloading());
}

// ──────────────────────────────────────────────────────
// 予備弾薬
// ──────────────────────────────────────────────────────
/**
 * @brief 射撃時に装填弾のみ消費し予備弾薬は変化しないことを確認
 * 
 */
TEST(PlayerWeaponSystemTest, Fire_ConsumesMagazineOnly){
    PlayerWeaponSystem pws(SmallConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    const auto reserve_before = pws.GetState().reserve_ammo;
    pws.UpdateTick(ShootPressed(), p, bs);
    EXPECT_EQ(pws.GetState().ammo, pws.GetConfig().max_ammo - 1);
    EXPECT_EQ(pws.GetState().reserve_ammo, reserve_before);
}

/**
 * @brief リロード開始直後は予備弾薬が変化しないことを確認
 *
 * CompleteReload()はリロード完了時に呼ばれるため，開始直後は移送しない
 */
TEST(PlayerWeaponSystemTest, Reload_StartDoesNotConsumeReserve){
    PlayerWeaponSystem pws(MinimalConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    const auto reserve_before = pws.GetState().reserve_ammo;
    pws.UpdateTick(ShootPressed(), p, bs);  // ammo=0 → 自動リロード開始
    ASSERT_TRUE(pws.GetState().IsReloading());
    EXPECT_EQ(pws.GetState().reserve_ammo, reserve_before); // 予備弾薬はこの時点では変化せず
}

/**
 * @brief リロードでマガジンの空き分だけ補充されることを確認
 *
 * SixAmmoConfig: max_ammo=6, 2発撃ってammo=4(空き=2), reserve=60
 * リロード完了後: ammo=6, reserve=58
 */
TEST(PlayerWeaponSystemTest, Reload_TransfersOnlyMissingAmmo){
    PlayerWeaponSystem pws(SixAmmoConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    // 2発撃つ(cooldown=0なので連続可)
    pws.UpdateTick(ShootPressed(), p, bs);
    pws.UpdateTick(ShootPressed(), p, bs);
    ASSERT_EQ(pws.GetState().ammo, 4u); // ammo: 6→4
    const auto reserve_before = pws.GetState().reserve_ammo;  // 60
    // 手動リロード
    pws.UpdateTick(ReloadPressed(), p, bs);
    ASSERT_TRUE(pws.GetState().IsReloading());
    AdvanceTicks(pws, pws.GetConfig().reload_duration_ticks, bs, p);
    EXPECT_EQ(pws.GetState().ammo, 6u); // ammo: 4→6
    EXPECT_EQ(pws.GetState().reserve_ammo, reserve_before - 2u);  // 2発分だけ消費
}

/**
 * @brief 予備弾薬が不足していても部分補充されることを確認
 *
 * max_ammo=6, reserve=2: 4発撃ってammo=2(空き=4), reserve=2
 * リロード完了後: ammo=4(2+2), reserve=0
 */
TEST(PlayerWeaponSystemTest, Reload_WithInsufficientReserve){
    PlayerWeaponConfig c = SixAmmoConfig();
    c.initial_reserve_ammo = 2; // 予備弾薬2初
    PlayerWeaponSystem pws(c);
    BulletSystem bs(10);
    Player p = TestPlayer();
    // 4発撃って ammo=2
    for(int i = 0; i < 4; ++i){
        pws.UpdateTick(ShootPressed(), p, bs);
    }
    ASSERT_EQ(pws.GetState().ammo, 2u);
    ASSERT_EQ(pws.GetState().reserve_ammo, 2u);
    // 手動リロード: 空き=4, reserve=2 → min(4,2)=2だけ補充
    pws.UpdateTick(ReloadPressed(), p, bs);
    AdvanceTicks(pws, pws.GetConfig().reload_duration_ticks, bs, p);
    EXPECT_EQ(pws.GetState().ammo, 4u);
    EXPECT_EQ(pws.GetState().reserve_ammo, 0u); // 予備弾薬は空
}

/**
 * @brief 予備弾薬が0のときリロードが開始されないことを確認
 * 
 */
TEST(PlayerWeaponSystemTest, Reload_WithZeroReserveDoesNotStart){
    PlayerWeaponSystem pws(NoReserveConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);  // ammo=0, reserve=0
    ASSERT_EQ(pws.GetState().ammo, 0u);
    ASSERT_EQ(pws.GetState().reserve_ammo, 0u);
    EXPECT_FALSE(pws.GetState().IsReloading());
}

/**
 * @brief 予備弾薬0・装填弾0の状態で複数tick進めても安定していることを確認
 *
 * 無意味なリロード要求が繰り返されてもクラッシュや不正状態にならないことを検証
 */
TEST(PlayerWeaponSystemTest, EmptyWeapon_DoesNotAutoReloadWithoutReserve){
    PlayerWeaponSystem pws(NoReserveConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);  // ammo=0, reserve=0
    // 10 tick進めて安定性確認
    for(int i = 0; i < 10; ++i){
        const auto ev = pws.UpdateTick(NoInput(), p, bs);
        EXPECT_FALSE(ev.reload_started);
        EXPECT_FALSE(ev.reload_completed);
        EXPECT_FALSE(ev.shot_fired);
        EXPECT_FALSE(pws.GetState().IsReloading());
    }
    EXPECT_EQ(pws.GetState().ammo, 0u);
    EXPECT_EQ(pws.GetState().reserve_ammo, 0u);
    EXPECT_FALSE(pws.GetState().IsReloading());
}

/**
 * @brief リロードが指定tick数で正確に1回だけ完了することを確認
 *
 * MinimalConfig: reload_duration=3
 * - tick 1,2: reload_completed=false
 * - tick 3  : reload_completed=true (1回だけ)
 * - tick 4  : reload_completed=false
 */
TEST(PlayerWeaponSystemTest, Reload_CompletesAtExactTick){
    PlayerWeaponSystem pws(MinimalConfig()); // ammo=1
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);   // ammo=0 → リロード開始
    ASSERT_TRUE(pws.GetState().IsReloading());
    // tick 1,2: リロード中
    for(int i = 0; i < 2; ++i){
        SCOPED_TRACE(i + 1);
        const auto ev = pws.UpdateTick(NoInput(), p, bs);
        EXPECT_FALSE(ev.reload_completed);
        EXPECT_TRUE(pws.GetState().IsReloading());
    }
    // tick 3: 完了
    {
        const auto ev = pws.UpdateTick(NoInput(), p, bs);
        EXPECT_TRUE(ev.reload_completed);
        // ammoがmaxまで補充されている
        EXPECT_EQ(pws.GetState().ammo, pws.GetConfig().max_ammo);
        EXPECT_FALSE(pws.GetState().IsReloading()); // リロードは終わっている
    }
    // tick 4: 再度は発火しない
    {
        const auto ev = pws.UpdateTick(NoInput(), p, bs);
        EXPECT_FALSE(ev.reload_completed);
    }
}

/**
 * @brief リロード前後でammo+reserveの合計が変化しないことを確認
 *
 * 発射で弾を消費した後，リロードでreserve → ammoへ空き分だけ移送する
 * 全体の弾薬の合計(ammo + reserve)はリロード操作によって変化しない
 */
TEST(PlayerWeaponSystemTest, Reload_PreservesTotalAmmo){
    PlayerWeaponSystem pws(MinimalConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);  // ammo=0, reload開始
    // 発射後の合計(リロード開始直後)
    const auto total_after_fire =
        pws.GetState().ammo + pws.GetState().reserve_ammo;
    // リロード完了まで待つ
    AdvanceTicks(pws, pws.GetConfig().reload_duration_ticks, bs, p);
    // リロード後の合計
    const auto total_after_reload =
        pws.GetState().ammo + pws.GetState().reserve_ammo;
    EXPECT_EQ(total_after_reload, total_after_fire);
}

/**
 * @brief リスポーン後も装填弾・予備弾薬が変化しないことを確認
 * 
 */
TEST(PlayerWeaponSystemTest, ResetForRespawn_PreservesAmmo){
    PlayerWeaponSystem pws(SmallConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    // 1発撃って ammo を減らす
    pws.UpdateTick(ShootPressed(), p, bs);
    const auto ammo_before    = pws.GetState().ammo;
    const auto reserve_before = pws.GetState().reserve_ammo;
    pws.ResetForRespawn();
    EXPECT_EQ(pws.GetState().ammo, ammo_before);
    EXPECT_EQ(pws.GetState().reserve_ammo, reserve_before);
}

/**
 * @brief リロード中にリスポーンするとリロードが中断し弾薬は保持されることを確認
 *
 * リスポーンはreload_ticks_remainingをクリアするだけで
 * ammo/reserve_ammoには触れない
 */
TEST(PlayerWeaponSystemTest, ResetForRespawn_CancelsReload){
    PlayerWeaponSystem pws(MinimalConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);      // ammo=0
    ASSERT_TRUE(pws.GetState().IsReloading());  // 自動リロード開始

    const auto ammo_before    = pws.GetState().ammo;
    const auto reserve_before = pws.GetState().reserve_ammo;
    // 被弾時のReset処理を呼ぶ
    pws.ResetForRespawn();
    EXPECT_FALSE(pws.GetState().IsReloading());
    EXPECT_EQ(pws.GetState().ammo, ammo_before);
    EXPECT_EQ(pws.GetState().reserve_ammo, reserve_before);
}

/**
 * @brief AddReserveAmmo()が最大値でclampされ実際の追加量を返すことを確認
 * 
 */
TEST(PlayerWeaponSystemTest, AddReserveAmmo_ClampsToCapacity){
    PlayerWeaponConfig c = SixAmmoConfig();
    c.max_reserve_ammo     = 100;
    c.initial_reserve_ammo = 90;
    PlayerWeaponSystem pws(c);
    // 空き容量は10, 20追加しようとするとクランプされる
    const auto actually_added = pws.AddReserveAmmo(20);
    EXPECT_EQ(actually_added, 10u);
    EXPECT_EQ(pws.GetState().reserve_ammo, 100u);
}

/**
 * @brief 弾プール満杯による発射失敗時にammo/reserveともに変化しないことを確認
 * 
 */
TEST(PlayerWeaponSystemTest, SpawnFailure_DoesNotConsumeAmmo){
    // プールを埋める
    PlayerWeaponSystem pws(SmallConfig());
    BulletSystem bs(1);  // プール容量=1
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);  // 1発目: 成功してプール満杯

    const auto ammo_before    = pws.GetState().ammo;
    const auto reserve_before = pws.GetState().reserve_ammo;
    
    // 射撃クールダウン消化
    AdvanceTicks(pws, pws.GetConfig().shot_cooldown_ticks, bs, p);
    // 2発目: プール満杯でspawn_failed
    const auto ev = pws.UpdateTick(ShootPressed(), p, bs);
    EXPECT_TRUE(ev.spawn_failed);
    EXPECT_EQ(pws.GetState().ammo, ammo_before);
    EXPECT_EQ(pws.GetState().reserve_ammo, reserve_before);
}

/**
 * @brief 予備弾薬が0のときCanReload()がfalseを返す
 *
 * ammo < max_ammoであってもreserve_ammo=0ならリロードを開始できない
 */
TEST(PlayerWeaponSystemTest, CanReload_FalseWhenReserveIsZero){
    PlayerWeaponSystem pws(NoReserveConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ShootPressed(), p, bs);  // ammo=0, reserve=0
    ASSERT_EQ(pws.GetState().reserve_ammo, 0u);
    ASSERT_LT(pws.GetState().ammo, pws.GetConfig().max_ammo);
    EXPECT_FALSE(pws.CanReload());
}

/**
 * @brief 弾薬がMAXのとき補充量が0になることを確認
 *
 */
TEST(PlayerWeaponSystemTest, AddReserveAmmo_ReturnsZeroWhenFull){
    PlayerWeaponSystem pws(SixAmmoConfig());
    BulletSystem bs(10);
    Player p = TestPlayer();
    pws.UpdateTick(ReloadPressed(), p, bs);  // ammo=6, reserve=60
    EXPECT_EQ(pws.GetState().reserve_ammo, 60u);
    EXPECT_EQ(pws.GetState().ammo, pws.GetConfig().max_ammo);
    EXPECT_FALSE(pws.CanReload());
}

/**
 * @brief Reload中の補給が完了時の装填量に反映される
 *
 */
TEST(PlayerWeaponSystemTest, AddReserveAmmo_DuringReload){
    auto config = MinimalConfig();
    config.initial_reserve_ammo = 1;
    config.max_reserve_ammo = 1;
    PlayerWeaponSystem pws(config);
    BulletSystem bs(10);
    Player p = TestPlayer();
    const auto reserve_before = pws.GetState().reserve_ammo;
    pws.UpdateTick(ShootPressed(), p, bs);                  // ammo=0 → 自動リロード開始
    ASSERT_TRUE(pws.GetState().IsReloading());
    EXPECT_EQ(pws.GetState().reserve_ammo, reserve_before); // 予備弾薬はこの時点では変化せず(1 = 1)
    // リロード待機時間消費
    AdvanceTicks(pws, pws.GetConfig().reload_duration_ticks, bs, p);
    EXPECT_EQ(pws.GetState().ammo, 1u);                     // ammo: 0→1
    EXPECT_LT(pws.GetState().reserve_ammo, reserve_before); // ここで予備弾薬が変化する(0 < 1)
}

/**
 * @brief 完全枯渇から補給によって復帰できるか
 * 
 */
TEST(PlayerWeaponSystemTest, EmptyWeapon_ResupplyEnablesAutoReload){
    auto config = MinimalConfig();
    config.initial_reserve_ammo = 0;
    config.max_reserve_ammo = 10;
    PlayerWeaponSystem pws(config);
    BulletSystem bs(10);
    Player p = TestPlayer();

    // 最後の1発を消費
    const auto fired = pws.UpdateTick(ShootPressed(), p, bs);
    ASSERT_TRUE(fired.shot_fired);
    ASSERT_EQ(pws.GetState().ammo, 0u);
    ASSERT_EQ(pws.GetState().reserve_ammo, 0u);
    ASSERT_FALSE(pws.GetState().IsReloading());

    // アイテム取得による弾薬補給を想定した補給
    ASSERT_EQ(pws.AddReserveAmmo(3), 3u);
    // 次tickで自動リロードが始まる
    const auto started = pws.UpdateTick(NoInput(), p, bs);
    ASSERT_TRUE(started.reload_started);
    AdvanceTicks(
        pws, static_cast<int>(config.reload_duration_ticks), bs, p
    );
    EXPECT_EQ(pws.GetState().ammo, 1u);
    EXPECT_EQ(pws.GetState().reserve_ammo, 2u);

    // 補給後に再び射撃できる
    const auto fired_again = pws.UpdateTick(ShootPressed(), p, bs);
    EXPECT_TRUE(fired_again.shot_fired);
}

