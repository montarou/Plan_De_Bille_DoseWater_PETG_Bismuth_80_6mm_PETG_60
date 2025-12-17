#include "DetectorConstruction.hh"

#include "G4RunManager.hh"
#include "G4NistManager.hh"
#include "G4Box.hh"
#include "G4Orb.hh"
#include "G4Sphere.hh"
#include "G4LogicalVolume.hh"
#include "G4PVPlacement.hh"
#include "G4SystemOfUnits.hh"
#include "G4VisAttributes.hh"
#include "G4Colour.hh"
#include "G4UserLimits.hh"
#include "G4UnitsTable.hh"  // Pour G4BestUnit

DetectorConstruction::DetectorConstruction()
: G4VUserDetectorConstruction(),
fDetecteurRP_log(nullptr),
fPlaqueX(10.0*cm),      // Largeur en X : 10 cm
fPlaqueY(10.0*cm),      // Largeur en Y : 10 cm
// ═══════════════════════════════════════════════════════════════════
// STRUCTURE SANDWICH : W/PETG (6mm) + POUDRE Bi 80% (6mm) + W/PETG (6mm) = 18 mm
// ═══════════════════════════════════════════════════════════════════
fPlaqueZ(18.0*mm),               // Épaisseur totale : 18 mm (INCHANGÉ)
fPlaquePosZ(4.65*cm),            // Centre à z = 4.65 cm (INCHANGÉ)
fWPETG_thickness(6.0*mm),        // Épaisseur de chaque couche W/PETG : 6 mm (était 7 mm)
fBiPowder_thickness(6.0*mm),     // Épaisseur de la couche poudre Bi : 6 mm (était 4 mm)
fPackingFraction(0.80),          // Tassement 80% (était 70%)
fPETG(nullptr),
fTungsten(nullptr),
fW_PETG(nullptr),
fBismuth(nullptr),
fBi_powder(nullptr)
{ }

DetectorConstruction::~DetectorConstruction()
{ }

G4VPhysicalVolume* DetectorConstruction::Construct()
{
    G4NistManager* nist = G4NistManager::Instance();

    // =============================================================================
    // MATÉRIAUX
    // =============================================================================

    G4Material* air = nist->FindOrBuildMaterial("G4_AIR");
    G4Material* water = nist->FindOrBuildMaterial("G4_WATER");

    // =============================================================================
    // TUNGSTÈNE (W) - depuis la base de données NIST
    // =============================================================================
    fTungsten = nist->FindOrBuildMaterial("G4_W");

    // =============================================================================
    // PETG
    // Approximation PETG ~ PET (C10 H8 O4) avec densité typique 1.27 g/cm3
    // =============================================================================
    G4Element* elC = nist->FindOrBuildElement("C");
    G4Element* elH = nist->FindOrBuildElement("H");
    G4Element* elO = nist->FindOrBuildElement("O");

    fPETG = new G4Material("PETG", 1.27*g/cm3, 3, kStateSolid);
    fPETG->AddElement(elC, 10);
    fPETG->AddElement(elH,  8);
    fPETG->AddElement(elO,  4);

    // =============================================================================
    // Mélange W/PETG : 75%/25% (fractions massiques)
    // =============================================================================
    G4double rhoW = fTungsten->GetDensity();
    G4double rhoPETG = fPETG->GetDensity();
    G4double massFracW = 0.75;    // 75% en masse de W
    G4double massFracPETG = 0.25; // 25% en masse de PETG

    // Règle des mélanges: 1/ρ_mix = Σ(w_i / ρ_i)
    G4double rhoMix = 1.0 / (massFracW/rhoW + massFracPETG/rhoPETG);

    fW_PETG = new G4Material("W_PETG_75_25", rhoMix, 2, kStateSolid);
    fW_PETG->AddMaterial(fTungsten, massFracW);
    fW_PETG->AddMaterial(fPETG, massFracPETG);

    G4cout << "\n=== Material Properties ===" << G4endl;
    G4cout << "W/PETG 75%/25%:" << G4endl;
    G4cout << "  W density      = " << G4BestUnit(rhoW, "Volumic Mass") << G4endl;
    G4cout << "  PETG density   = " << G4BestUnit(rhoPETG, "Volumic Mass") << G4endl;
    G4cout << "  Mix density    = " << G4BestUnit(rhoMix, "Volumic Mass") << G4endl;

    // =============================================================================
    // POUDRE DE BISMUTH (80% de tassement)
    // ═══════════════════════════════════════════════════════════════════
    // Le bismuth solide a une densité de 9.78 g/cm³ (NIST: 9.747)
    // La poudre tassée à 80% a une densité de 0.80 × 9.747 = 7.798 g/cm³
    //
    // Pour Geant4, on crée un matériau avec la densité réduite mais
    // les mêmes propriétés atomiques que le bismuth solide.
    // =============================================================================

    fBismuth = nist->FindOrBuildMaterial("G4_Bi");
    G4double rhoBi_solid = fBismuth->GetDensity();  // 9.747 g/cm³
    G4double rhoBi_powder = fPackingFraction * rhoBi_solid;  // 7.798 g/cm³

    // Créer le matériau poudre de bismuth avec densité réduite
    // On utilise la même composition atomique que le Bi solide
    G4Element* elBi = nist->FindOrBuildElement("Bi");

    fBi_powder = new G4Material("Bi_powder_80pct", rhoBi_powder, 1, kStateSolid);
    fBi_powder->AddElement(elBi, 1);

    G4cout << "\n=== Poudre de Bismuth ===" << G4endl;
    G4cout << "  Bi solide density    = " << G4BestUnit(rhoBi_solid, "Volumic Mass") << G4endl;
    G4cout << "  Packing fraction     = " << fPackingFraction*100 << " %" << G4endl;
    G4cout << "  Bi powder density    = " << G4BestUnit(rhoBi_powder, "Volumic Mass") << G4endl;
    G4cout << "  Z (Bismuth)          = 83" << G4endl;
    G4cout << "===========================" << G4endl;

    G4cout << "\nDetector material: Water (H2O)" << G4endl;
    G4cout << "  Density = " << water->GetDensity()/(g/cm3) << " g/cm3" << G4endl;
    G4cout << "===========================\n" << G4endl;

    // =============================================================================
    // WORLD (MONDE)
    // =============================================================================

    G4double world_size = 400*cm;
    G4Box* solidWorld = new G4Box("World",
                                  world_size/2,
                                  world_size/2,
                                  world_size/2);

    G4LogicalVolume* logicWorld = new G4LogicalVolume(solidWorld, air, "World");

    G4VPhysicalVolume* physWorld = new G4PVPlacement(0,
                                                     G4ThreeVector(),
                                                     logicWorld,
                                                     "World",
                                                     0,
                                                     false,
                                                     0);

    logicWorld->SetVisAttributes(G4VisAttributes::GetInvisible());

    // ===================================================================
    // ENVELOPPE
    // ===================================================================
    G4Material* envelope_mat = nist->FindOrBuildMaterial("G4_AIR");

    G4Box* solidEnveloppe = new G4Box("Enveloppe", 40*cm, 40*cm, 40*cm);

    G4LogicalVolume* logicEnveloppe = new G4LogicalVolume(solidEnveloppe, envelope_mat, "Enveloppe");

    new G4PVPlacement(nullptr,
                      G4ThreeVector(),
                      logicEnveloppe,
                      "Enveloppe",
                      logicWorld,
                      false,
                      0,
                      true);

    G4VisAttributes* enveloppeVis = new G4VisAttributes(G4Colour(1.0, 1.0, 1.0, 0.1));
    enveloppeVis->SetVisibility(true);
    logicEnveloppe->SetVisAttributes(enveloppeVis);

    // ═══════════════════════════════════════════════════════════════════
    // STRUCTURE SANDWICH : W/PETG (6mm) + POUDRE Bi 80% (6mm) + W/PETG (6mm)
    // ═══════════════════════════════════════════════════════════════════
    // Dimensions : 10 cm × 10 cm × 18 mm (total) - INCHANGÉ
    // Face avant : z = 3.75 cm - INCHANGÉ
    // Centre global : z = 4.65 cm - INCHANGÉ
    // Face arrière : z = 5.55 cm - INCHANGÉ
    //
    // Structure (de la source vers le détecteur) :
    //   1. W/PETG avant      : 6 mm (z = 3.75 à 4.35 cm)
    //   2. POUDRE BISMUTH    : 6 mm (z = 4.35 à 4.95 cm)
    //   3. W/PETG arrière    : 6 mm (z = 4.95 à 5.55 cm)
    // ═══════════════════════════════════════════════════════════════════

    G4double plaque_front_z = fPlaquePosZ - fPlaqueZ/2;  // 3.75 cm

    // Positions des centres de chaque couche
    G4double wpetg1_center_z = plaque_front_z + fWPETG_thickness/2;  // 3.75 + 0.3 = 4.05 cm
    G4double bipowder_center_z = plaque_front_z + fWPETG_thickness + fBiPowder_thickness/2;  // 3.75 + 0.6 + 0.3 = 4.65 cm
    G4double wpetg2_center_z = plaque_front_z + fWPETG_thickness + fBiPowder_thickness + fWPETG_thickness/2;  // 3.75 + 0.6 + 0.6 + 0.3 = 5.25 cm

    // ───────────────────────────────────────────────────────────────
    // COUCHE 1 : W/PETG AVANT (6 mm)
    // ───────────────────────────────────────────────────────────────
    G4Box* solidWPETG1 = new G4Box("WPETG_Front",
                                   fPlaqueX/2,
                                   fPlaqueY/2,
                                   fWPETG_thickness/2);

    G4LogicalVolume* logicWPETG1 = new G4LogicalVolume(solidWPETG1,
                                                       fW_PETG,
                                                       "WPETG_FrontLog");

    new G4PVPlacement(nullptr,
                      G4ThreeVector(0, 0, wpetg1_center_z),
                      logicWPETG1,
                      "WPETG_Front",
                      logicEnveloppe,
                      false,
                      0,
                      true);

    // Attributs visuels (vert pour W/PETG)
    G4VisAttributes* wpetgVis = new G4VisAttributes(G4Colour(0.0, 0.8, 0.0, 0.5));
    wpetgVis->SetForceSolid(true);
    logicWPETG1->SetVisAttributes(wpetgVis);

    // ───────────────────────────────────────────────────────────────
    // COUCHE 2 : POUDRE DE BISMUTH 80% (6 mm)
    // ───────────────────────────────────────────────────────────────
    G4Box* solidBiPowder = new G4Box("BiPowder",
                                     fPlaqueX/2,
                                     fPlaqueY/2,
                                     fBiPowder_thickness/2);

    G4LogicalVolume* logicBiPowder = new G4LogicalVolume(solidBiPowder,
                                                         fBi_powder,
                                                         "BiPowderLog");

    new G4PVPlacement(nullptr,
                      G4ThreeVector(0, 0, bipowder_center_z),
                      logicBiPowder,
                      "BiPowder",
                      logicEnveloppe,
                      false,
                      0,
                      true);

    // Attributs visuels (rose/magenta pour Bismuth)
    G4VisAttributes* biPowderVis = new G4VisAttributes(G4Colour(0.9, 0.4, 0.7, 0.7));
    biPowderVis->SetForceSolid(true);
    logicBiPowder->SetVisAttributes(biPowderVis);

    // ───────────────────────────────────────────────────────────────
    // COUCHE 3 : W/PETG ARRIÈRE (6 mm)
    // ───────────────────────────────────────────────────────────────
    G4Box* solidWPETG2 = new G4Box("WPETG_Back",
                                   fPlaqueX/2,
                                   fPlaqueY/2,
                                   fWPETG_thickness/2);

    G4LogicalVolume* logicWPETG2 = new G4LogicalVolume(solidWPETG2,
                                                       fW_PETG,
                                                       "WPETG_BackLog");

    new G4PVPlacement(nullptr,
                      G4ThreeVector(0, 0, wpetg2_center_z),
                      logicWPETG2,
                      "WPETG_Back",
                      logicEnveloppe,
                      false,
                      0,
                      true);

    logicWPETG2->SetVisAttributes(wpetgVis);

    // Face arrière du sandwich
    G4double plaque_back_z = fPlaquePosZ + fPlaqueZ/2;   // 5.55 cm

    // =============================================================================
    // PLANS DE COMPTAGE (UPSTREAM ET DOWNSTREAM)
    // =============================================================================
    // Upstream : inchangé à 2 mm de la face avant
    // Downstream : 2 mm de la nouvelle face arrière (5.55 cm)

    G4double detector_thickness = 2.0*mm;
    G4double detector_gap = 2.0*mm;  // Espace entre plaque et détecteur
    G4double detector_size = 12.0*cm;  // Légèrement plus grand que la plaque

    G4double upstream_detector_z = plaque_front_z - detector_gap - detector_thickness/2.0;
    // MODIFICATION : downstream suit la nouvelle face arrière
    G4double downstream_detector_z = plaque_back_z + detector_gap + detector_thickness/2.0;

    G4Box* solidDetector = new G4Box("Detector",
                                     detector_size/2.0,
                                     detector_size/2.0,
                                     detector_thickness/2.0);

    // ───────────────────────────────────────────────────────────────
    // UPSTREAM DETECTOR
    // ───────────────────────────────────────────────────────────────

    G4LogicalVolume* logicUpstreamDetector = new G4LogicalVolume(solidDetector, air, "UpstreamDetector");

    G4VisAttributes* upstreamVisAtt = new G4VisAttributes(G4Colour(0.0, 0.0, 1.0, 0.3));
    upstreamVisAtt->SetForceSolid(true);
    logicUpstreamDetector->SetVisAttributes(upstreamVisAtt);

    new G4PVPlacement(0,
                      G4ThreeVector(0., 0., upstream_detector_z),
                      logicUpstreamDetector,
                      "UpstreamDetector",
                      logicEnveloppe,
                      false,
                      0,
                      false);

    // ───────────────────────────────────────────────────────────────
    // DOWNSTREAM DETECTOR
    // ───────────────────────────────────────────────────────────────

    G4LogicalVolume* logicDownstreamDetector = new G4LogicalVolume(solidDetector, air, "DownstreamDetector");

    G4VisAttributes* downstreamVisAtt = new G4VisAttributes(G4Colour(1.0, 0.0, 0.0, 0.3));
    downstreamVisAtt->SetForceSolid(true);
    logicDownstreamDetector->SetVisAttributes(downstreamVisAtt);

    new G4PVPlacement(0,
                      G4ThreeVector(0., 0., downstream_detector_z),
                      logicDownstreamDetector,
                      "DownstreamDetector",
                      logicEnveloppe,
                      false,
                      0,
                      false);


    // =============================================================================
    // DÉTECTEUR DOSE (sphère d'EAU à z = 20 cm)
    // =============================================================================

    G4double distance_plaque_detecteur = 14.45*cm;  // Distance face arrière → centre détecteur
    G4double dose_position_z = plaque_back_z + distance_plaque_detecteur;  //
    G4double dose_radius = 2.0*cm;

    G4Orb* doseDetector_solid = new G4Orb("DoseDetector", dose_radius);

    G4LogicalVolume* doseDetector_log = new G4LogicalVolume(
        doseDetector_solid,
        water,
        "DoseDetectorLog");

    // User Limits : steps courts dans le détecteur
    G4double maxStep = 0.1*mm;
    G4UserLimits* doseLimits = new G4UserLimits(maxStep);
    doseDetector_log->SetUserLimits(doseLimits);

    // Attributs visuels (bleu pour l'eau)
    G4VisAttributes* doseVis = new G4VisAttributes(G4Colour(0.0, 0.5, 1.0, 0.5));
    doseVis->SetForceSolid(true);
    doseDetector_log->SetVisAttributes(doseVis);

    G4ThreeVector dose_position = G4ThreeVector(0, 0, dose_position_z);

    new G4PVPlacement(
        0,
        dose_position,
        doseDetector_log,
        "DoseDetector",
        logicEnveloppe,
        false,
        0,
        true);

    // =============================================================================
    // CALCULS POUR L'AFFICHAGE
    // =============================================================================
    G4double dose_volume = (4.0/3.0) * M_PI * std::pow(dose_radius, 3);
    G4double water_density = water->GetDensity();
    G4double dose_mass = dose_volume * water_density;

    G4double wpetg_volume = fPlaqueX * fPlaqueY * fWPETG_thickness;
    G4double bipowder_volume = fPlaqueX * fPlaqueY * fBiPowder_thickness;
    G4double wpetg_mass = wpetg_volume * fW_PETG->GetDensity();
    G4double bipowder_mass = bipowder_volume * fBi_powder->GetDensity();
    G4double total_mass = 2 * wpetg_mass + bipowder_mass;

    // Masse surfacique
    G4double surface = fPlaqueX * fPlaqueY;
    G4double wpetg_surfacic_mass = wpetg_mass / surface;
    G4double bipowder_surfacic_mass = bipowder_mass / surface;
    G4double total_surfacic_mass = total_mass / surface;

    G4double source_z = 2.0*cm;
    G4double distance_source_detecteur = dose_position_z - source_z;

    // =============================================================================
    // AFFICHAGE RÉCAPITULATIF
    // =============================================================================
    G4cout << "\n╔═════════════════════════════════════════════════════════════════╗" << G4endl;
    G4cout << "║      PROGRAMME : MESURE DE DOSE DANS L'EAU                        ║" << G4endl;
    G4cout << "║      (Version SANDWICH : W/PETG + POUDRE Bi 80% + W/PETG)         ║" << G4endl;
    G4cout << "╠═════════════════════════════════════════════════════════════════=═╣" << G4endl;
    G4cout << "║                                                                   ║" << G4endl;
    G4cout << "║ STRUCTURE SANDWICH :                                              ║" << G4endl;
    G4cout << "║ ┌────────────────────────────────────────────────────────────┐    ║" << G4endl;
    G4cout << "║ │  W/PETG avant  │  POUDRE Bi 80% │  W/PETG arrière │        │    ║" << G4endl;
    G4cout << "║ │     6 mm       │     6 mm       │     6 mm        │ =18 mm │    ║" << G4endl;
    G4cout << "║ └────────────────────────────────────────────────────────────┘    ║" << G4endl;
    G4cout << "║                                                                   ║" << G4endl;
    G4cout << "║ • Dimensions X×Y: " << fPlaqueX/cm << " × " << fPlaqueY/cm << " cm     ║" << G4endl;
    G4cout << "║ • Épaisseur totale: " << fPlaqueZ/mm << " mm                      ║" << G4endl;
    G4cout << "║ • Position centre : z = " << fPlaquePosZ/cm << " cm               ║" << G4endl;
    G4cout << "║ • Face avant      : z = " << plaque_front_z/cm << " cm            ║" << G4endl;
    G4cout << "║ • Face arrière    : z = " << plaque_back_z/cm << " cm             ║" << G4endl;
    G4cout << "║                                                                   ║" << G4endl;
    G4cout << "╟───────────────────────────────────────────────────────────────────╢" << G4endl;
    G4cout << "║ COUCHE 1 - W/PETG AVANT :                                         ║" << G4endl;
    G4cout << "║ • Épaisseur       : " << fWPETG_thickness/mm << " mm              ║" << G4endl;
    G4cout << "║ • Position centre : z = " << wpetg1_center_z/cm << " cm           ║" << G4endl;
    G4cout << "║ • Densité         : " << fW_PETG->GetDensity()/(g/cm3) << "g/cm³    ║" << G4endl;
    G4cout << "║ • Masse            : " << wpetg_mass/g << " g                     ║" << G4endl;
    G4cout << "║ • Masse surfacique : " << wpetg_surfacic_mass/(g/cm2) << " g/cm²  ║" << G4endl;
    G4cout << "║                                                                   ║" << G4endl;
    G4cout << "╟───────────────────────────────────────────────────────────────────╢" << G4endl;
    G4cout << "║ COUCHE 2 - POUDRE DE BISMUTH :                                    ║" << G4endl;
    G4cout << "║ • Épaisseur       : " << fBiPowder_thickness/mm << " mm           ║" << G4endl;
    G4cout << "║ • Position centre : z = " << bipowder_center_z/cm << " cm         ║" << G4endl;
    G4cout << "║ • Tassement       : " << fPackingFraction*100 << " %              ║" << G4endl;
    G4cout << "║ • Densité (poudre): " << fBi_powder->GetDensity()/(g/cm3) << "g/cm³ ║" << G4endl;
    G4cout << "║ • Densité (solide): " << rhoBi_solid/(g/cm3) << " g/cm³           ║" << G4endl;
    G4cout << "║ • Z (Bismuth)     : 83                                            ║" << G4endl;
    G4cout << "║ • Masse           : " << bipowder_mass/g << " g                   ║" << G4endl;
    G4cout << "║ • Masse surfacique: " << bipowder_surfacic_mass/(g/cm2) << " g/cm² ║" << G4endl;
    G4cout << "║                                                                   ║" << G4endl;
    G4cout << "╟───────────────────────────────────────────────────────────────────╢" << G4endl;
    G4cout << "║ COUCHE 3 - W/PETG ARRIÈRE :                                       ║" << G4endl;
    G4cout << "║ • Épaisseur       : " << fWPETG_thickness/mm << " mm              ║" << G4endl;
    G4cout << "║ • Position centre : z = " << wpetg2_center_z/cm << " cm           ║" << G4endl;
    G4cout << "║ • Masse           : " << wpetg_mass/g << " g                      ║" << G4endl;
    G4cout << "║ • Masse surfacique: " << wpetg_surfacic_mass/(g/cm2) << " g/cm²   ║" << G4endl;
    G4cout << "║                                                                   ║" << G4endl;
    G4cout << "╟───────────────────────────────────────────────────────────────────╢" << G4endl;
    G4cout << "║ TOTAL SANDWICH :                                                  ║" << G4endl;
    G4cout << "║ • Masse totale    : " << total_mass/g << " g                      ║" << G4endl;
    G4cout << "║ • Masse surfacique: " << total_surfacic_mass/(g/cm2) << " g/cm²   ║" << G4endl;
    G4cout << "║                                                                   ║" << G4endl;
    G4cout << "╟───────────────────────────────────────────────────────────────────╢" << G4endl;
    G4cout << "║ COMPARAISON AVEC CONFIG. PRÉCÉDENTE (Bi 70%, 4mm) :               ║" << G4endl;
    G4cout << "║ • Bi 70% (4mm) : masse surf. Bi = 2.73 g/cm²                      ║" << G4endl;
    G4cout << "║ • Bi 80% (6mm) : masse surf. Bi = " << bipowder_surfacic_mass/(g/cm2) << " g/cm²                      ║" << G4endl;
    G4cout << "║ • Gain en Bi  : +" << (bipowder_surfacic_mass/(g/cm2) - 2.73)/2.73*100 << " %                                        ║" << G4endl;
    G4cout << "║                                                                   ║" << G4endl;
    G4cout << "╟───────────────────────────────────────────────────────────────────╢" << G4endl;
    G4cout << "║ PLANS DE COMPTAGE :                                               ║" << G4endl;
    G4cout << "║ • Upstream           : z = " << upstream_detector_z/cm << " cm    ║" << G4endl;
    G4cout << "║ • Downstream         : z = " << downstream_detector_z/cm << " cm  ║" << G4endl;
    G4cout << "║                                                                   ║" << G4endl;
    G4cout << "╟───────────────────────────────────────────────────────────────────╢" << G4endl;
    G4cout << "║ DÉTECTEUR DOSE DANS L'EAU :                                       ║" << G4endl;
    G4cout << "║ • Position centre    : z = " << dose_position_z/cm << " cm        ║" << G4endl;
    G4cout << "║ • Distance source    : " << distance_source_detecteur/cm << " cm  ║" << G4endl;
    G4cout << "║ • Rayon              : " << dose_radius/cm << " cm                ║" << G4endl;
    G4cout << "║ • Masse              : " << dose_mass/g << " g                    ║" << G4endl;
    G4cout << "║                                                                   ║" << G4endl;
    G4cout << "╚══════════════════════════════════════════════════════════=════════╝\n" << G4endl;

    return physWorld;
}
