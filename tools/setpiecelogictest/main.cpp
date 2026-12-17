#include "onthepitch/setpiece/setpiecelogic.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace setpiecelogic;

namespace {

bool Near(float actual, float expected) {
  return std::fabs(actual - expected) < 0.001f;
}

void Check(bool condition, const char *message) {
  if (!condition) {
    std::fprintf(stderr, "setpiecelogictest failed: %s\n", message);
    std::abort();
  }
}

void SetPieceTakerAimMirrorsStrongFootAndCurrentSide() {
  PenaltyAim rightFootFirstChoice = PlanAIPenaltyAim(false, 1, 0.30f, 0.10f);
  PenaltyAim rightFootSwappedSide = PlanAIPenaltyAim(false, -1, 0.30f, 0.10f);
  PenaltyAim leftFootFirstChoice = PlanAIPenaltyAim(true, 1, 0.30f, 0.10f);
  PenaltyAim leftFootSwappedSide = PlanAIPenaltyAim(true, -1, 0.30f, 0.10f);

  Check(rightFootFirstChoice.lateral < 0.0f, "right-footed taker prefers kicker-left");
  Check(rightFootSwappedSide.lateral > 0.0f, "right-footed target mirrors after halftime");
  Check(leftFootFirstChoice.lateral > 0.0f, "left-footed taker prefers kicker-right");
  Check(leftFootSwappedSide.lateral < 0.0f, "left-footed target mirrors after halftime");
  Check(Near(rightFootFirstChoice.height, rightFootSwappedSide.height), "right-footed height is side invariant");
  Check(Near(leftFootFirstChoice.height, leftFootSwappedSide.height), "left-footed height is side invariant");

  PenaltyAim center = PlanAIPenaltyAim(true, -1, 0.10f, 0.90f);
  Check(Near(center.lateral, 0.0f), "center penalty aim stays on the goal centreline");
  Check(Near(center.height, 1.25f), "the central target sometimes uses middle height");
  Check(Near(PlanAIPenaltyAim(true, 1, 0.10f, 0.50f).height, 0.30f),
        "the central target is more often low");
  Check(Near(PlanAIPenaltyAim(true, 1, 0.10f, 0.98f).height, 1.75f),
        "the central target can rarely be high");
}

void SetPieceTakerPowerFavorsThreeQuarterStrength() {
  Check(Near(PlanAIPenaltyPower(0.50f), 0.75f), "three-quarter power is most frequent");
  Check(Near(PlanAIPenaltyPower(0.75f), 1.0f), "maximum power is occasional");
  Check(Near(PlanAIPenaltyPower(0.95f), 0.5f), "half power remains possible");
}

void PenaltySpreadCanBePlannedFromExplicitRolls() {
  PenaltyShotPlan plan = PlanPenaltyShot(PenaltyAim{ 0.0f, 0.0f }, 0.75f, 0.0f, 0.25f);
  Check(Near(plan.lateral, 0.61875f), "the explicit spread rolls produce a stable aim point");
  Check(Near(plan.height, 0.0f), "zero angle keeps the sample on the lateral axis");
  Check(Near(plan.speed, 29.5f), "penalty speed follows the supplied charge");
}

void AIPenaltySpreadStaysInsideTheGoalFrame() {
  PenaltyAim highSideAim{ _default_AI_PenaltyAimLateral, _default_AI_PenaltyHighAimY };
  PenaltyShotPlan lateralExtreme = PlanAIPenaltyShot(highSideAim, 1.0f, 0.0f, 1.0f);
  PenaltyShotPlan heightExtreme = PlanAIPenaltyShot(highSideAim, 1.0f, 0.25f, 1.0f);

  Check(lateralExtreme.lateral < goalHalfWidth - 0.11f,
        "the maximum AI spread keeps the ball inside the post");
  Check(heightExtreme.height < goalHeight - 0.11f,
        "the maximum AI spread keeps the ball below the crossbar");
}

void KickOffTargetSelectionFollowsPowerAndProtectsEmptySpace() {
  // Typical kickoff layout for side == +1 (own half is +x).
  const Vector3 origin(-0.3f, 0.0f, 0.0f);
  const std::vector<Vector3> teammates = {
      Vector3(11.0f,  8.0f, 0.0f), // 0: CM top (near)
      Vector3(11.0f, -8.0f, 0.0f), // 1: CM bottom (near)
      Vector3( 6.0f, 15.0f, 0.0f), // 2: LM top flank
      Vector3( 6.0f,-15.0f, 0.0f), // 3: RM bottom flank
      Vector3(27.5f,  3.0f, 0.0f), // 4: CB top (deep)
      Vector3(27.5f, -3.0f, 0.0f), // 5: CB bottom (deep)
  };

  // Light tap holding toward own goal picks a nearby CM, not the deep CB.
  int tapBack = SelectKickOffTarget(teammates, origin, 1, Vector3(1.0f, 0.0f, 0.0f), 8.0f);
  Check(tapBack == 0 || tapBack == 1, "light tap back selects nearby midfielder, not deep CB");

  // Long hold toward own goal reaches the deep CB.
  int holdBack = SelectKickOffTarget(teammates, origin, 1, Vector3(1.0f, 0.0f, 0.0f), 30.0f);
  Check(holdBack == 4 || holdBack == 5, "long hold back selects deep defender");

  // Neutral stick defaults back into our half.
  int neutralTap = SelectKickOffTarget(teammates, origin, 1, Vector3(0.0f, 0.0f, 0.0f), 8.0f);
  Check(neutralTap == 0 || neutralTap == 1, "neutral tap selects nearby midfielder behind");

  // Forward aim into empty opponent half falls back safely to a teammate behind.
  int forwardTap = SelectKickOffTarget(teammates, origin, 1, Vector3(-1.0f, 0.0f, 0.0f), 8.0f);
  Check(forwardTap == 0 || forwardTap == 1, "straight-forward aim falls back to nearby teammate behind");

  // Forward-diagonal aim clamps to the flank on that side instead of empty space.
  int forwardUp = SelectKickOffTarget(teammates, origin, 1, Vector3(-0.7f, 0.7f, 0.0f), 12.0f);
  Check(forwardUp == 2, "forward-up aim clamps to upper flank teammate");

  int forwardDown = SelectKickOffTarget(teammates, origin, 1, Vector3(-0.7f, -0.7f, 0.0f), 12.0f);
  Check(forwardDown == 3, "forward-down aim clamps to lower flank teammate");

  // Mirror check for side == -1 (own half is -x).
  std::vector<Vector3> mirrored;
  for (const Vector3 &pos : teammates) {
    mirrored.push_back(Vector3(-pos.coords[0], pos.coords[1], 0.0f));
  }
  const Vector3 mirroredOrigin(0.3f, 0.0f, 0.0f);
  int tapBackMirrored = SelectKickOffTarget(mirrored, mirroredOrigin, -1, Vector3(-1.0f, 0.0f, 0.0f), 8.0f);
  Check(tapBackMirrored == 0 || tapBackMirrored == 1, "mirrored light tap back selects nearby midfielder");
  int holdBackMirrored = SelectKickOffTarget(mirrored, mirroredOrigin, -1, Vector3(-1.0f, 0.0f, 0.0f), 30.0f);
  Check(holdBackMirrored == 4 || holdBackMirrored == 5, "mirrored long hold back selects deep defender");
}

}

int main() {
  SetPieceTakerAimMirrorsStrongFootAndCurrentSide();
  SetPieceTakerPowerFavorsThreeQuarterStrength();
  PenaltySpreadCanBePlannedFromExplicitRolls();
  AIPenaltySpreadStaysInsideTheGoalFrame();
  KickOffTargetSelectionFollowsPowerAndProtectsEmptySpace();
}
