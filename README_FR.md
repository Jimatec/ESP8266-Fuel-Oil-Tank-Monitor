# Jauge fioul connectée ESP8266

[English](README.md) | [Français](README_FR.md)

## Présentation
Jauge ultrasonique pour cuve rectangulaire de fioul domestique, avec Wemos D1, JSN-SR04T, MQTT Discovery et Home Assistant. Le support original en PLA est en service depuis environ 2023, sans dégradation observée après trois ans (retour de l’auteur, non qualification).

## Autres applications

Bien qu'initialement conçu et testé pour une cuve de fioul domestique, ce système de mesure ultrasonique sans contact peut également être utilisé pour d'autres liquides compatibles, notamment :

- Les récupérateurs d'eau de pluie
- Les réserves d'eau
- Les cuves d'arrosage
- Les réservoirs d'autres liquides compatibles

Les dimensions de la cuve sont paramétrables depuis l'interface Web intégrée. Le programme actuel calcule le volume pour une cuve rectangulaire. Les autres applications n'ont pas été testées par l'auteur.

## Installation
Installer Arduino IDE, le cœur ESP8266, PubSubClient et ArduinoJson (API v6). Sélectionner la carte Wemos D1 correspondant au matériel. Ouvrir le sketch dans `firmware/Jauge_Fioul_MQTT_V5/`, renseigner les identifiants Wi-Fi et MQTT et adapter l’adresse IP statique, passerelle, DNS et masque. Téléverser par USB. Configurer les dimensions intérieures de la cuve et l’offset via `/config` (cm). Les dimensions par défaut sont celles du prototype, pas des valeurs universelles. Activer MQTT Discovery dans Home Assistant.

## Mesure
Cinq lectures, au moins deux valides entre 15 et 250 cm, médiane et offset, filtre exponentiel alpha 0,10. Hausse du niveau correspondant à une baisse de distance supérieure à 3 cm : confirmation sur trois cycles avec tolérance de 1,5 cm. Autres écarts supérieurs à 12 cm rejetés. Intervalle par défaut : 120 s. Volume en litres = longueur × largeur × hauteur de liquide / 1000 (cm). Respecter la zone morte réelle du capteur.

## Interface
`/` état, `/json` données, `/config` réglages EEPROM, `/update` téléversement du binaire .bin. Arduino OTA également disponible. Le sketch porte le nom V5 et affiche V5.1 au démarrage.
<p align="center">
  <img src="images/web-interface.jpg" width="500" alt="Interface Web embarquée">
</p>

## Intégration Home Assistant

Grâce à MQTT Discovery, les capteurs sont automatiquement
créés dans Home Assistant.

Les principales mesures disponibles sont :

- Distance mesurée par le capteur ultrasonique
- Hauteur de liquide dans la cuve
- Volume restant en litres
- Niveau de remplissage en pourcentage

Ces données permettent de créer un tableau de bord,
de suivre l'évolution du stock de fioul, de calculer
la consommation et de définir des alertes de niveau bas.

<p align="center">
  <img src="images/home-assistant.jpg" width="420" alt="Tableau de bord Home Assistant">
</p>

Pour plus de détails sur la configuration MQTT,
consulter la [documentation Home Assistant](home-assistant/README.md).

## Sécurité et limites
Aucune authentification Web ou OTA ; MQTT non chiffré. Réseau local de confiance isolé uniquement, aucune exposition Internet. Ne jamais publier les identifiants réels. Les mesures MQTT retenues peuvent devenir obsolètes en cas de panne. Montage non certifié ATEX ; ne pas installer dans une zone exigeant du matériel certifié. Compatibilité chimique, étanchéité et sécurité du montage non qualifiées. Ne pas utiliser comme protection anti-débordement ou dispositif de sécurité. Vérifier les exigences applicables à la cuve avec un professionnel.

## Hardware / Matériel
[Wiring / Câblage](hardware/README.md) · [STL](hardware/3D-printing/ultrasonic-sensor-mount.stl) · [MQTT](home-assistant/README.md)

## Photos

<p align="center">
  <img src="images/build-01.jpg" width="220" alt="Project photo 1">
  <img src="images/build-02.jpg" width="220" alt="Project photo 2">
  <img src="images/build-03.jpg" width="220" alt="Project photo 3">
</p>

<p align="center">
  <img src="images/build-04.jpg" width="220" alt="Project photo 4">
  <img src="images/build-05.jpg" width="220" alt="Project photo 5">
  <img src="images/build-06.jpg" width="220" alt="Project photo 6">
</p>

## Licence

- Programme Arduino : [licence MIT](LICENSE).
- Conception 3D originale (STL) : [CC BY 4.0](LICENSE-CC-BY-4.0.md).
- Documentation et photographies : [CC BY 4.0](LICENSE-CC-BY-4.0.md).

La réutilisation, la modification et l'utilisation
commerciale sont autorisées conformément aux
conditions des licences respectives.

Merci de conserver la mention de l'auteur original.

Copyright (c) 2026 JIMATEC
