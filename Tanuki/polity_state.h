#ifndef TANUKI_POLITY_STATE_H
#define TANUKI_POLITY_STATE_H

#include <stdint.h>
#include <stdbool.h>

enum { BORDER_FRONT_COUNT = 3, CIVIC_EVENT_LIMIT = 24 };
typedef enum { FRONT_STANDOFF, FRONT_SKIRMISH, FRONT_WITHDRAWAL, FRONT_TRUCE } FrontPhase;
typedef enum { CIVIC_CONFLICT, CIVIC_SHIPMENT, CIVIC_REPAIR, CIVIC_DISCOVERY, CIVIC_PLAYER, CIVIC_RESEARCH, CIVIC_CENSUS } CivicEventKind;
typedef struct {
    uint32_t turn, animal_losses, human_losses;
    uint8_t phase, tension, truce, cargo;
    int8_t control;
} BorderFront;
typedef struct {
    uint32_t made, used, imported, exported;
    float live_until;
    uint8_t parts, seals;
} ArtifactWorkshop;
typedef struct {
    float time;
    uint8_t kind, town;
    char text[96];
} CivicEvent;
typedef struct {
    uint32_t inventor, researcher;
    uint8_t work, prototype; /* Object index plus one; zero has no prototype. */
    bool completed;
} CivicTechnology;
typedef struct {
    uint8_t wood, stone, census, project;
    CivicTechnology tech[2];
} TownResearch;
typedef struct {
    TownResearch research[6];
    BorderFront fronts[BORDER_FRONT_COUNT];
    CivicEvent events[CIVIC_EVENT_LIMIT];
    uint8_t event_cursor, event_count;
    int8_t allegiance;
} PolityState;

#endif
