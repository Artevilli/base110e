/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.
Copyright (C) 2000-2006 Tim Angus

This file is part of Tremulous.

Tremulous is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Tremulous is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Tremulous; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/

#include "g_local.h"

/*
==================
ScoreboardMessage
==================
*/
void
ScoreboardMessage(gentity_t *ent)
{
  char entry[1024];
  char string[1400];
  int stringlength;
  int i, j;
  gclient_t *cl;
  int numSorted;
  weapon_t weapon;
  upgrade_t upgrade;

  // send the latest information on all clients
  string[0] = '\0';
  stringlength = 0;

  numSorted = level.numConnectedClients;

  for(i = 0;i < numSorted;i++)
  {
    int ping;

    cl = &level.clients[level.sortedClients[i]];

    if (cl->pers.connected == CON_CONNECTING)
    {
      ping = -1;
    }
    else
    {
      //unlagged - true ping
      ping = cl->pers.realPing < 999 ? cl->pers.realPing:999;
      //unlagged - true ping
    }

    //If (loop) client is a spectator, they have nothing, so indicate such. 
    //Only send the client requesting the scoreboard the weapon/upgrades information for members of their team. If they are not on a team, send it all.
    if (cl->sess.sessionTeam != TEAM_SPECTATOR && (ent->client->pers.teamSelection == PTE_NONE || cl->pers.teamSelection == ent->client->pers.teamSelection))
    {
      weapon = cl->ps.weapon;

      if (BG_InventoryContainsUpgrade(UP_BATTLESUIT, cl->ps.stats))
      {
        upgrade = UP_BATTLESUIT;
      }
      else if (BG_InventoryContainsUpgrade(UP_JETPACK, cl->ps.stats))
      {
        upgrade = UP_JETPACK;
      }
      else if (BG_InventoryContainsUpgrade(UP_BATTPACK, cl->ps.stats))
      {
        upgrade = UP_BATTPACK;
      }
      else if (BG_InventoryContainsUpgrade(UP_HELMET, cl->ps.stats))
      {
        upgrade = UP_HELMET;
      }
      else if (BG_InventoryContainsUpgrade(UP_LIGHTARMOUR, cl->ps.stats))
      {
        upgrade = UP_LIGHTARMOUR;
      }
      else
      {
        upgrade = UP_NONE;
      }
    }
    else
    {
      weapon = WP_NONE;
      upgrade = UP_NONE;
    }

    Com_sprintf(entry, sizeof(entry), " %d %d %d %d %d %d", level.sortedClients[i], cl->pers.score, ping, (level.time - cl->pers.enterTime) / 60000, weapon, upgrade);

    j = (int)strlen(entry);

    if (stringlength + j > 1024)
    {
      break;
    }

    strcpy(string + stringlength, entry);
    stringlength += j;
  }

  trap_SendServerCommand(ent - g_entities, va("scores %i %i %i%s", i, level.alienKills, level.humanKills, string));
}


/*
==================
Cmd_Score_f

Request current scoreboard information
==================
*/
static void
Cmd_Score_f(gentity_t *ent)
{
  ScoreboardMessage(ent);
}


/*
==================
CheatsOk
==================
*/
static qbool
CheatsOk(gentity_t *ent)
{
  if (!g_cheats.integer)
  {
    trap_SendServerCommand(ent - g_entities, va("print \"Cheats are not enabled on this server.\n\""));
    return qfalse;
  }

  if (ent->health <= 0)
  {
    trap_SendServerCommand(ent - g_entities, "print \"You must be alive to use this command.\n\"");
    return qfalse;
  }

  return qtrue;
}


/*
==================
ConcatArgs
==================
*/
char *
ConcatArgs(int start)
{
  static char line[MAX_STRING_CHARS];
  char arg[MAX_STRING_CHARS];
  int i, c, tlen;
  int len;

  len = 0;
  c = trap_Argc();

  for(i = start;i < c;i++)
  {
    trap_Argv(i, arg, sizeof(arg));
    tlen = (int)strlen(arg);

    if (len + tlen >= sizeof(line) - 1)
    {
      break;
    }

    memcpy(line + len, arg, tlen);
    len += tlen;

    if (i != c - 1)
    {
      line[len++] = ' ';
    }
  }

  line[len] = '\0';
  return line;
}


/*
==================
SanitizeString

Remove case and control characters
==================
*/
static void
SanitizeString(const char *in, char *out)
{
  while(*in)
  {
    if (*in == 27)
    {
      in += 2; //skip color code
      continue;
    }

    if (*in < ' ')
    {
      in++;
      continue;
    }

    *out = tolower(*in);
    out++;
    in++;
  }

  *out = '\0';
}


/*
==================
G_ClientNumberFromString

Returns a player number for either a number or name string
Returns -1 if invalid
==================
*/
static int
G_ClientNumberFromString(gentity_t *to, char *s)
{
  gclient_t *cl;
  int idnum;
  char s2[MAX_STRING_CHARS];
  char n2[MAX_STRING_CHARS];

  // numeric values are just slot numbers
  if (s[0] >= '0' && s[0] <= '9')
  {
    idnum = atoi(s);

    if ((unsigned)idnum >= (unsigned)level.maxclients)
    {
      trap_SendServerCommand(to - g_entities, va("print \"Bad client slot: %i\n\"", idnum));
      return -1;
    }

    cl = &level.clients[idnum];

    if (cl->pers.connected == CON_DISCONNECTED)
    {
      trap_SendServerCommand(to - g_entities, va("print \"Client %i is not active\n\"", idnum));
      return -1;
    }

    return idnum;
  }

  //check for a name match
  SanitizeString(s, s2);

  for(idnum = 0, cl = level.clients;idnum < level.maxclients;idnum++, cl++)
  {
    if (cl->pers.connected != CON_CONNECTED)
    {
      continue;
    }

    SanitizeString(cl->pers.netname, n2);

    if (!strcmp(n2, s2))
    {
      return idnum;
    }
  }

  trap_SendServerCommand(to - g_entities, va("print \"User %s is not on the server\n\"", s));
  return -1;
}
  
/*
==================
Cmd_Give_f

Give items to a client
==================
*/
static void
Cmd_Give_f(gentity_t *ent)
{
  char *name;
  qbool give_all = qfalse;

  if (!CheatsOk(ent))
  {
    return;
  }

  name = ConcatArgs(1);

  if (Q_stricmp(name, "all") == 0)
  {
    give_all = qtrue;
  }

  if (give_all || Q_stricmp(name, "health") == 0)
  {
    ent->health = ent->client->ps.stats[STAT_MAX_HEALTH];
    BG_AddUpgradeToInventory(UP_MEDKIT, ent->client->ps.stats);

    if (!give_all)
    {
      return;
    }
  }

  if (give_all || Q_stricmpn(name, "funds", 5) == 0)
  {
    int credits = give_all ? HUMAN_MAX_CREDITS:atoi(name + 6);

    G_AddCreditToClient(ent->client, credits, qtrue);

    if (!give_all)
    {
      return;
    }
  }

  if (give_all || Q_stricmp(name, "stamina") == 0)
  {
    ent->client->ps.stats[STAT_STAMINA] = MAX_STAMINA;

    if (!give_all)
    {
      return;
    }
  }

  if (Q_stricmp(name, "poison") == 0)
  {
    ent->client->ps.stats[STAT_STATE] |= SS_BOOSTED;
    ent->client->lastBoostedTime = level.time;

    if (!give_all)
    {
      return;
    }
  }

  if (give_all || Q_stricmp(name, "ammo") == 0)
  {
    int maxAmmo, maxClips;
    gclient_t *client = ent->client;

    if (client->ps.weapon != WP_ALEVEL3_UPG && BG_FindInfinteAmmoForWeapon(client->ps.weapon))
    {
      return;
    }

    BG_FindAmmoForWeapon(client->ps.weapon, &maxAmmo, &maxClips);

    if (BG_FindUsesEnergyForWeapon(client->ps.weapon) && BG_InventoryContainsUpgrade(UP_BATTPACK, client->ps.stats))
      maxAmmo = (int)((float)maxAmmo * BATTPACK_MODIFIER);

    BG_PackAmmoArray(client->ps.weapon, client->ps.ammo, client->ps.powerups, maxAmmo, maxClips);
  }
}


/*
==================
Cmd_God_f

Sets client to godmode

argv(0) god
==================
*/
static void
Cmd_God_f(gentity_t *ent)
{
  const char *msg;

  if (!CheatsOk(ent))
  {
    return;
  }

  ent->flags ^= FL_GODMODE;

  if (!(ent->flags & FL_GODMODE))
  {
    msg = "godmode OFF\n";
  }
  else
  {
    msg = "godmode ON\n";
  }

  trap_SendServerCommand(ent - g_entities, va("print \"%s\"", msg));
}


/*
==================
Cmd_Notarget_f

Sets client to notarget

argv(0) notarget
==================
*/
static void
Cmd_Notarget_f(gentity_t *ent)
{
  const char *msg;

  if (!CheatsOk(ent))
  {
    return;
  }

  ent->flags ^= FL_NOTARGET;

  if (!(ent->flags & FL_NOTARGET))
  {
    msg = "notarget OFF\n";
  }
  else
  {
    msg = "notarget ON\n";
  }

  trap_SendServerCommand(ent - g_entities, va("print \"%s\"", msg));
}


/*
==================
Cmd_Noclip_f

argv(0) noclip
==================
*/
static void
Cmd_Noclip_f(gentity_t *ent)
{
  const char *msg;

  if (!CheatsOk(ent))
  {
    return;
  }

  if (ent->client->noclip)
  {
    msg = "noclip OFF\n";
  }
  else
  {
    msg = "noclip ON\n";
  }

  ent->client->noclip = !ent->client->noclip;

  trap_SendServerCommand(ent - g_entities, va("print \"%s\"", msg));
}


/*
==================
Cmd_LevelShot_f

This is just to help generate the level pictures
for the menus.  It goes to the intermission immediately
and sends over a command to the client to resize the view,
hide the scoreboard, and take a special screenshot
==================
*/
static void
Cmd_LevelShot_f(gentity_t *ent)
{
  if (!CheatsOk(ent))
  {
    return;
  }

  if (!ent->client->pers.localClient)
  {
    trap_SendServerCommand(ent - g_entities, "print \"The levelshot command must be executed by a local client\n\"");
    return;
  }

  BeginIntermission();
  trap_SendServerCommand(ent - g_entities, "clientLevelShot");
}

/*
=================
Cmd_Kill_f
=================
*/
static void
Cmd_Kill_f(gentity_t *ent)
{
  qbool hasGranger = (ent->client->pers.classSelection == PCL_ALIEN_BUILDER0 || ent->client->pers.classSelection == PCL_ALIEN_BUILDER0_UPG);
  qbool hasCkit = (BG_InventoryContainsWeapon(WP_HBUILD, ent->client->ps.stats) || BG_InventoryContainsWeapon(WP_HBUILD2, ent->client->ps.stats));

  if (ent->client->sess.sessionTeam == TEAM_SPECTATOR)
  {
    return;
  }

  if (ent->client->ps.stats[STAT_PTEAM] == PTE_NONE)
  {
    return;
  }

  if (ent->client->ps.stats[STAT_STATE] & SS_INFESTING)
  {
    return;
  }

  if (ent->client->ps.stats[STAT_STATE] & SS_HOVELING)
  {
    trap_SendServerCommand(ent - g_entities, "print \"Leave the hovel first (use your destroy key)\n\"");
    return;
  }

  if (ent->health <= 0)
  {
    return;
  }

  //guard against selling the HBUILD weapons exploit
  if ((hasGranger || hasCkit) && ent->client->ps.stats[STAT_MISC] > 0)
  {
    trap_SendServerCommand(ent - g_entities, "print \"Wait for build timer to expire.\n\"");
    return;
  }

  ent->flags &= ~FL_GODMODE;
  ent->client->ps.stats[STAT_HEALTH] = ent->health = -999;
  player_die(ent, ent, ent, 100000, MOD_SUICIDE);
}


/*
=================
G_ChangeTeam
=================
*/
void
G_ChangeTeam(gentity_t *ent, pTeam_t newTeam)
{
  pTeam_t oldTeam = ent->client->pers.teamSelection;

  ent->client->pers.teamSelection = newTeam;

  if (oldTeam != newTeam)
  {
    //if the client is in a queue make sure they are removed from it before changing
    if (oldTeam == PTE_ALIENS)
    {
      G_RemoveFromSpawnQueue(&level.alienSpawnQueue, ent->client->ps.clientNum);
    }
    else if (oldTeam == PTE_HUMANS)
    {
      G_RemoveFromSpawnQueue(&level.humanSpawnQueue, ent->client->ps.clientNum);
    }

    if (oldTeam == PTE_HUMANS)
    {
      ent->client->pers.credit = ent->client->pers.credit * ALIEN_MAX_KILLS / HUMAN_MAX_CREDITS;
    }

    if (newTeam == PTE_HUMANS)
    {
      ent->client->pers.credit = ent->client->pers.credit * HUMAN_MAX_CREDITS / ALIEN_MAX_KILLS;
    }

    ent->client->pers.classSelection = PCL_NONE;
    ClientSpawn(ent, NULL, NULL, NULL);

    ent->client->pers.joinedATeam = qtrue;

    //update ClientInfo
    G_WriteClientSessionData(ent->client);
    ClientUserinfoChanged(ent->client->ps.clientNum);
  }
}

/*
=================
Cmd_Team_f
=================
*/
static void
Cmd_Team_f(gentity_t *ent)
{
  pTeam_t team;
  pTeam_t oldteam;
  char s[MAX_TOKEN_CHARS];

  trap_Argv(1, s, sizeof(s));

  if (s[0] == '\0')
  {
    trap_SendServerCommand(ent - g_entities, va("print \"team: %i\n\"", ent->client->pers.teamSelection));
    return;
  }

  oldteam = ent->client->pers.teamSelection;

  if (!Q_stricmp(s, "spectate"))
  {
    team = PTE_NONE;
  }
  else if (g_forceAutoSelect.integer != 0 && Q_stricmp(s, "auto") != 0)
  {
    trap_SendServerCommand(ent - g_entities, "print \"You may only use 'Auto select' to join a team.\n\"");
    return;
  }
  else if (!Q_stricmp(s, "aliens"))
  {
    if (g_teamForceBalance.integer && level.numAlienClients > level.numHumanClients)
    {
      G_TriggerMenu(ent->client->ps.clientNum, MN_A_TEAMFULL);
      return;
    }

    team = PTE_ALIENS;
  }
  else if (!Q_stricmp(s, "humans"))
  {
    if (g_teamForceBalance.integer && level.numHumanClients > level.numAlienClients)
    {
      G_TriggerMenu(ent->client->ps.clientNum, MN_H_TEAMFULL);
      return;
    }

    team = PTE_HUMANS;
  }
  else if (!Q_stricmp(s, "auto"))
  {
    if (level.numHumanClients > level.numAlienClients)
    {
      team = PTE_ALIENS;
    }
    else if (level.numHumanClients < level.numAlienClients)
    {
      team = PTE_HUMANS;
    }
    else
    {
      team = PTE_ALIENS + (rand() % 2);
    }
  }
  else
  {
    trap_SendServerCommand(ent - g_entities, va("print \"Unknown team: %s\n\"", s));
    return;
  }

  if (oldteam != PTE_NONE)
  {
    //revert any casted votes
    if (oldteam != team)
    {
      G_RevertVote(ent->client);
    }
  }

  if (oldteam != team)
  {
    G_ChangeTeam(ent, team);

    if (team == PTE_ALIENS)
    {
      G_BroadcastServerCommand(ent - g_entities, va("print \"%s" S_COLOR_WHITE " joined the aliens\n\"", ent->client->pers.netname));
    }
    else if (team == PTE_HUMANS)
    {
      G_BroadcastServerCommand(ent - g_entities, va("print \"%s" S_COLOR_WHITE " joined the humans\n\"", ent->client->pers.netname));
    }
  }
}


/*
==================
G_Say
==================
*/
static void
G_SayTo(gentity_t *ent, gentity_t *other, int mode, int color, const char *name, const char *message)
{
  if (!other)
  {
    return;
  }

  if (!other->inuse)
  {
    return;
  }

  if (!other->client)
  {
    return;
  }

  if (other->client->pers.connected != CON_CONNECTED)
  {
    return;
  }

  if ((mode == SAY_TEAM || mode == SAY_ACTION_T) && !OnSameTeam(ent, other))
  {
    return;
  }
  
  trap_SendServerCommand(other - g_entities, va("%s \"%s%c%c%s\" %i", (mode == SAY_TEAM || mode == SAY_ACTION_T) ? "tchat":"chat", name, Q_COLOR_ESCAPE, color, message, ent - g_entities));
}

#define EC    "\x19"

static void
G_Say(gentity_t *ent, gentity_t *target, int mode, const char *chatText)
{
  int j;
  gentity_t *other;
  int color;
  char name[64 + 64 + 12]; //name + location + formatting
  //don't let text be too long for malicious reasons
  char text[MAX_SAY_TEXT];
  char location[64];

  switch(mode)
  {
    default:

    case
    SAY_ALL:
      G_LogPrintf("say: %s: %s\n", ent->client->pers.netname, chatText);
      Com_sprintf(name, sizeof(name), "%s%c%c"EC": ", ent->client->pers.netname, Q_COLOR_ESCAPE, COLOR_WHITE);
      color = COLOR_GREEN;
      break;

    case
    SAY_TEAM:
      G_LogPrintf("sayteam: %s: %s\n", ent->client->pers.netname, chatText);

      if (Team_GetLocationMsg(ent, location, sizeof(location)))
      {
        Com_sprintf(name, sizeof(name), EC"(%s%c%c"EC") (%s)"EC": ", ent->client->pers.netname, Q_COLOR_ESCAPE, COLOR_WHITE, location);
      }
      else
      {
        Com_sprintf(name, sizeof(name), EC"(%s%c%c"EC")"EC": ", ent->client->pers.netname, Q_COLOR_ESCAPE, COLOR_WHITE);
      }

      if (ent->client->pers.teamSelection == PTE_NONE)
      {
        color = COLOR_YELLOW;
      }
      else
      {
        color = COLOR_CYAN;
      }

      break;

    case
    SAY_TELL:
      if (target && OnSameTeam(target, ent) && Team_GetLocationMsg(ent, location, sizeof(location)))
      {
        Com_sprintf(name, sizeof(name), EC"[%s%c%c"EC"] (%s)"EC": ", ent->client->pers.netname, Q_COLOR_ESCAPE, COLOR_WHITE, location);
      }
      else
      {
        Com_sprintf(name, sizeof(name), EC"[%s%c%c"EC"]"EC": ", ent->client->pers.netname, Q_COLOR_ESCAPE, COLOR_WHITE);
      }

      color = COLOR_MAGENTA;
      break;
    }

  Q_strncpyz(text, chatText, sizeof(text));

  if (target)
  {
    G_SayTo(ent, target, mode, color, name, text);
    return;
  }

  //echo the text to the console
  if (g_dedicated.integer)
  {
    G_Printf("%s%s\n", name, text);
  }

  //send it to all the appropriate clients
  for(j = 0;j < level.maxclients;j++)
  {
    other = &g_entities[j];
    G_SayTo(ent, other, mode, color, name, text);
  }
}


/*
==================
Cmd_Say_f
==================
*/
static void
Cmd_Say_f(gentity_t *ent, int mode, qbool arg0)
{
  char *p;

  if (trap_Argc() < 2 && !arg0)
  {
    return;
  }

  if (arg0)
  {
    p = ConcatArgs(0);
  }
  else
  {
    p = ConcatArgs(1);
  }

  G_Say(ent, NULL, mode, p);
}

/*
==================
Cmd_Tell_f
==================
*/
static void
Cmd_Tell_f(gentity_t *ent)
{
  int targetNum;
  gentity_t *target;
  char *p;
  char arg[MAX_TOKEN_CHARS];

  if (trap_Argc() < 2)
  {
    return;
  }

  trap_Argv(1, arg, sizeof(arg));
  targetNum = atoi(arg);

  if ((unsigned)targetNum >= (unsigned)level.maxclients)
  {
    return;
  }

  target = &g_entities[targetNum];

  if (!target->inuse || !target->client)
  {
    return;
  }

  p = ConcatArgs(2);

  G_LogPrintf("tell: %s to %s: %s\n", ent->client->pers.netname, target->client->pers.netname, p);
  G_Say(ent, target, SAY_TELL, p);

  //don't tell to the player self if it was already directed to this player
  //also don't send the chat back to a bot
  if (ent != target)
  {
    G_Say(ent, ent, SAY_TELL, p);
  }
}


/*
==================
Cmd_Where_f
==================
*/
static void
Cmd_Where_f(gentity_t *ent)
{
  trap_SendServerCommand(ent - g_entities, va("print \"%s\n\"", vtos(ent->s.origin)));
}


static const char *voteCommands[] =
{
  "map_restart",
  "map",
  "rotate",
  "nextmap",
  "kick",
  "clientkick",
  "g_forceAutoSelect",
  "g_suddenDeathMode",
  "g_suddenDeathTime",
  "g_teamForceBalance",
  "g_unlagged",
  "g_unlaggedProjectiles",
  "g_warmup",
  "g_warmupMode",
  "g_doWarmup",
  "timelimit",
  "random_map"
};


/*
==================
ValidVoteCommand

Input string can be modified by overwriting gametype number instead of text value, for example
==================
*/
static qbool
ValidVoteCommand(int clientNum, char *command)
{
  char buf[MAX_CVAR_VALUE_STRING];
  char *base;
  char *s;
  int i;

  if (strchr(command, ';') || strchr(command, '\n') || strchr(command, '\r'))
  {
    trap_SendServerCommand(clientNum, "print \"Invalid vote command.\n\"");
    return qfalse;
  }

  base = command;

  s = buf; //extract command name

  while(*command != '\0' && *command != ' ')
  {
    *s = *command;
    s++;
    command++;
  }

  *s = '\0';

  //point cmd on first argument
  while(*command == ' ' || *command == '\t')
  {
    command++;
  }

  for(i = 0;i < ARRAY_LEN(voteCommands);i++)
  {
    if (!Q_stricmp(buf, voteCommands[i]))
    {
      break;
    }
  }

  if (i == ARRAY_LEN(voteCommands))
  {
    trap_SendServerCommand(clientNum, "print \"Invalid vote command.\nVote commands are: \n"
        " map_restart, map <mapname>, rotate [round], nextmap\n"
        " kick <player>, clientkick <clientnum>\n"
        " g_unlagged <0|1>, g_unlaggedProjectiles <milliseconds>\n"
        " g_warmup <seconds>, g_warmupMode <0|1|2>, g_doWarmup <0|1>\n"
        " g_forceAutoSelect <0|1> g_teamForceBalance <0|1>\n"
        " g_suddenDeathMode <0|1|2>, g_suddenDeathTime <minutes>\n"
        " random_map.\n\"");
    return qfalse;
  }

  if (Q_stricmp(buf, "map") == 0)
  {
    if (!G_MapExist(command))
    {
      trap_SendServerCommand(clientNum, va("print \"No such map on server: %s.\n\"", command));
      return qfalse;
    }

    return qtrue;
  }

  if (Q_stricmp(buf, "nextmap") == 0)
  {
    strcpy(base, "rotate");
  }

  return qtrue;
}


/*
==================
Cmd_CallVote_f
==================
*/
void
Cmd_CallVote_f(gentity_t *ent)
{
  int i, n;
  char arg[MAX_STRING_TOKENS], *argn[4];
  char cmd[MAX_STRING_TOKENS], *s;

  if (!g_allowVote.integer)
  {
    trap_SendServerCommand(ent - g_entities, "print \"Voting is not allowed here.\n\"");
    return;
  }

  if (level.voteTime)
  {
    trap_SendServerCommand(ent - g_entities, "print \"A vote is already in progress.\n\"");
    return;
  }

  //if there is still a vote to be executed
  if (level.voteExecuteTime || level.restarted)
  {
    trap_SendServerCommand(ent - g_entities, "print \"Previous vote command is still waiting execution^1.^7\n\"");
    return;
  }

  if (ent->client->pers.voteCount >= MAX_VOTE_COUNT)
  {
    trap_SendServerCommand(ent - g_entities, "print \"You have called the maximum number of votes.\n\"");
    return;
  }

  if (ent->client->ps.stats[STAT_PTEAM] == PTE_NONE)
  {
    trap_SendServerCommand(ent - g_entities, "print \"Not allowed to call a vote as spectator.\n\"");
    return;
  }

  //build command buffer
  arg[0] = '\0';
  s = arg;

  for(i = 1;i < trap_Argc();i++)
  {
    if (arg[0])
    {
      s = Q_stradd(s, " ");
    }

    trap_Argv(i, cmd, sizeof(cmd));
    s = Q_stradd(s, cmd);
  }

  //split by ';' separators
  n = Com_Split(arg, argn, ARRAY_LEN(argn), ';');

  if (n == 0 || *argn[0] == '\0')
  {
    return; //empty callvote command?
  }

  //validate all split commands
  for(i = 0;i < n;i++)
  {
    //make sure it is a valid command to vote on
    if (!ValidVoteCommand(ent - g_entities, argn[i]))
    {
      return;
    }
  }

  //rebuild command buffer
  cmd[0] = '\0';

  for(s = cmd, i = 0;i < n;i++)
  {
    if (cmd[0])
    {
      s = Q_stradd(s, ";");
    }

    s = Q_stradd(s, argn[i]);
  }

  Com_sprintf(level.voteString, sizeof(level.voteString), cmd);
  Com_sprintf(level.voteDisplayString, sizeof(level.voteDisplayString), "%s", level.voteString);

  trap_SendServerCommand(-1, va("print \"%s called a vote(%s).\n\"", ent->client->pers.netname, cmd));

  //start the voting, the caller automatically votes yes
  level.voteTime = level.time;
  level.voteYes = 1;
  level.voteNo = 0;

  for(i = 0;i < level.maxclients;i++)
  {
    level.clients[i].ps.eFlags &= ~EF_VOTED;
    level.clients[i].pers.voted = 0;
  }

  ent->client->ps.eFlags |= EF_VOTED;
  ent->client->pers.voted = 1;

  ent->client->pers.voteCount++;

  trap_SetConfigstring(CS_VOTE_TIME, va("%i", level.voteTime));
  trap_SetConfigstring(CS_VOTE_STRING, level.voteDisplayString);
  trap_SetConfigstring(CS_VOTE_YES, va("%i", level.voteYes));
  trap_SetConfigstring(CS_VOTE_NO, va("%i", level.voteNo));
}


/*
==================
Cmd_Vote_f
==================
*/
static void
Cmd_Vote_f(gentity_t *ent)
{
  char msg[64];

  if (!level.voteTime)
  {
    trap_SendServerCommand(ent - g_entities, "print \"No vote in progress.\n\"");
    return;
  }

  if (ent->client->pers.voted != 0)
  {
    trap_SendServerCommand(ent - g_entities, "print \"Vote already cast.\n\"");
    return;
  }

  if (ent->client->ps.stats[STAT_PTEAM] == PTE_NONE)
  {
    trap_SendServerCommand(ent - g_entities, "print \"Not allowed to vote as spectator.\n\"");
    return;
  }

  trap_SendServerCommand(ent - g_entities, "print \"Vote cast.\n\"");

  ent->client->ps.eFlags |= EF_VOTED;

  trap_Argv(1, msg, sizeof(msg));

  if (msg[0] == 'y' || msg[0] == 'Y' || msg[0] == '1')
  {
    level.voteYes++;
    ent->client->pers.voted = 1;
    trap_SetConfigstring(CS_VOTE_YES, va("%i", level.voteYes));
  }
  else
  {
    level.voteNo++;
    ent->client->pers.voted = -1;
    trap_SetConfigstring(CS_VOTE_NO, va("%i", level.voteNo));
  }

  //a majority will be determined in CheckVote, which will also account
  //for players entering or leaving
}


void
G_RevertVote(gclient_t *client)
{
  if (level.voteTime)
  {
    if (client->pers.voted == 1)
    {
      level.voteYes--;
      client->pers.voted = 0;
      client->ps.eFlags &= ~EF_VOTED;
      trap_SetConfigstring(CS_VOTE_YES, va("%i", level.voteYes));
    }
    else if (client->pers.voted == -1)
    {
      level.voteNo--;
      client->pers.voted = 0;
      client->ps.eFlags &= ~EF_VOTED;
      trap_SetConfigstring(CS_VOTE_NO, va("%i", level.voteNo));
    }
  }

  if (client->ps.stats[STAT_PTEAM] == PTE_ALIENS || client->ps.stats[STAT_PTEAM] == PTE_HUMANS)
  {
    int cs_offset;

    if (client->ps.stats[STAT_PTEAM] == PTE_ALIENS)
    {
      cs_offset = 1;
    }
    else
    {
      cs_offset = 0;
    }

    if (client->pers.teamVoted == 1)
    {
      level.teamVoteYes[cs_offset]--;
      client->pers.teamVoted = 0;
      client->ps.eFlags &= ~EF_TEAMVOTED;
      trap_SetConfigstring(CS_TEAMVOTE_YES + cs_offset, va("%i", level.teamVoteYes[cs_offset]));
    }
    else if (client->pers.teamVoted == -1)
    {
      level.teamVoteNo[cs_offset]--;
      client->pers.teamVoted = 0;
      client->ps.eFlags &= ~EF_TEAMVOTED;
      trap_SetConfigstring(CS_TEAMVOTE_NO + cs_offset, va("%i", level.teamVoteNo[cs_offset]));
    }
  }
}


/*
==================
Cmd_CallTeamVote_f
==================
*/
static void
Cmd_CallTeamVote_f(gentity_t *ent)
{
  int i, team, cs_offset;
  char arg1[MAX_STRING_TOKENS];
  char arg2[MAX_STRING_TOKENS];
  
  team = ent->client->ps.stats[STAT_PTEAM];

  if (team == PTE_HUMANS)
  {
    cs_offset = 0;
  }
  else if (team == PTE_ALIENS)
  {
    cs_offset = 1;
  }
  else
  {
    return;
  }

  if (!g_allowVote.integer)
  {
    trap_SendServerCommand(ent - g_entities, "print \"Voting not allowed here.\n\"");
    return;
  }

  if (level.teamVoteTime[cs_offset])
  {
    trap_SendServerCommand(ent - g_entities, "print \"A team vote is already in progress.\n\"");
    return;
  }

  if (ent->client->pers.teamVoteCount >= MAX_VOTE_COUNT)
  {
    trap_SendServerCommand(ent - g_entities, "print \"You have called the maximum number of team votes.\n\"");
    return;
  }

  if (level.voteExecuteTime || level.restarted)
  {
    return;
  }

  if (ent->client->ps.stats[STAT_PTEAM] == PTE_NONE)
  {
    trap_SendServerCommand(ent - g_entities, "print \"Not allowed to call a vote as spectator.\n\"");
    return;
  }

  // make sure it is a valid command to vote on
  trap_Argv(1, arg1, sizeof(arg1));
  arg2[0] = '\0';

  for(i = 2;i < trap_Argc();i++)
  {
    if (i > 2)
    {
      strcat(arg2, " ");
    }

    trap_Argv(i, &arg2[strlen(arg2)], sizeof(arg2) - (int)strlen(arg2));
  }

  if (strchr(arg1, ';') || strchr(arg2, ';') || strchr(arg2, '\n') || strchr(arg2, '\r'))
  {
    trap_SendServerCommand(ent - g_entities, "print \"Invalid vote string.\n\"");
    return;
  }

  if (!Q_stricmp(arg1, "kick"))
  {
    char netname[MAX_NETNAME], kickee[MAX_NETNAME];

    Q_strncpyz(kickee, arg2, sizeof(kickee));
    Q_CleanStr(kickee);

    for(i = 0;i < level.maxclients;i++)
    {
      if (level.clients[i].pers.connected == CON_DISCONNECTED)
      {
        continue;
      }

      if (level.clients[i].ps.stats[STAT_PTEAM] != team)
      {
        continue;
      }

      Q_strncpyz(netname, level.clients[i].pers.netname, sizeof(netname));
      Q_CleanStr(netname);

      if (!Q_stricmp(netname, kickee))
      {
        break;
      }
    }

    if (i >= level.maxclients)
    {
      trap_SendServerCommand(ent - g_entities, va("print \"%s " S_COLOR_WHITE "is not a valid player on your team\n\"", arg2));
      return;
    }
  }
  else
  {
    trap_SendServerCommand(ent - g_entities, "print \"Invalid vote string.\n\"");
    trap_SendServerCommand(ent - g_entities, "print \"Team vote commands are: kick <player>.\n\"");
    return;
  }

  Com_sprintf(level.teamVoteString[cs_offset], sizeof(level.teamVoteString[cs_offset]), "%s %s", arg1, arg2);

  for(i = 0;i < level.maxclients;i++)
  {
    if (level.clients[i].pers.connected == CON_DISCONNECTED)
    {
      continue;
    }

    if (level.clients[i].ps.stats[STAT_PTEAM] == team)
    {
      trap_SendServerCommand(i, va("print \"%s called a team vote.\n\"", ent->client->pers.netname));
    }
  }

  //start the voting, the caller automatically votes yes
  level.teamVoteTime[cs_offset] = level.time;
  level.teamVoteYes[cs_offset] = 1;
  level.teamVoteNo[cs_offset] = 0;

  for(i = 0;i < level.maxclients;i++)
  {
    if (level.clients[i].ps.stats[STAT_PTEAM] == team)
    {
      level.clients[i].ps.eFlags &= ~EF_TEAMVOTED;
      level.clients[i].pers.teamVoted = 0;
    }
  }

  ent->client->ps.eFlags |= EF_TEAMVOTED;
  ent->client->pers.teamVoted = 1;

  ent->client->pers.teamVoteCount++;

  trap_SetConfigstring(CS_TEAMVOTE_TIME + cs_offset, va("%i", level.teamVoteTime[cs_offset]));
  trap_SetConfigstring(CS_TEAMVOTE_STRING + cs_offset, level.teamVoteString[cs_offset]);
  trap_SetConfigstring(CS_TEAMVOTE_YES + cs_offset, va("%i", level.teamVoteYes[cs_offset]));
  trap_SetConfigstring(CS_TEAMVOTE_NO + cs_offset, va("%i", level.teamVoteNo[cs_offset]));
}


/*
==================
Cmd_TeamVote_f
==================
*/
static void
Cmd_TeamVote_f(gentity_t *ent)
{
  int team, cs_offset;
  char msg[64];

  team = ent->client->ps.stats[STAT_PTEAM];

  if (team == PTE_HUMANS)
  {
    cs_offset = 0;
  }
  else if (team == PTE_ALIENS)
  {
    cs_offset = 1;
  }
  else
  {
    return;
  }

  if (!level.teamVoteTime[cs_offset])
  {
    trap_SendServerCommand(ent - g_entities, "print \"No team vote in progress.\n\"");
    return;
  }

  if (ent->client->pers.teamVoted != 0)
  {
    trap_SendServerCommand(ent - g_entities, "print \"Team vote already cast.\n\"");
    return;
  }

  if (ent->client->ps.stats[STAT_PTEAM] == PTE_NONE)
  {
    trap_SendServerCommand(ent - g_entities, "print \"Not allowed to vote as spectator.\n\"");
    return;
  }

  trap_SendServerCommand(ent - g_entities, "print \"Team vote cast.\n\"");

  ent->client->ps.eFlags |= EF_TEAMVOTED;
  ent->client->pers.voteCount++;

  trap_Argv(1, msg, sizeof(msg));

  if (msg[0] == 'y' || msg[1] == 'Y' || msg[1] == '1')
  {
    level.teamVoteYes[cs_offset]++;
    trap_SetConfigstring(CS_TEAMVOTE_YES + cs_offset, va("%i", level.teamVoteYes[cs_offset]));
  }
  else
  {
    level.teamVoteNo[cs_offset]++;
    trap_SetConfigstring(CS_TEAMVOTE_NO + cs_offset, va("%i", level.teamVoteNo[cs_offset]));
  }

  //a majority will be determined in TeamCheckVote, which will also account
  //for players entering or leaving
}


/*
=================
Cmd_SetViewpos_f
=================
*/
static void
Cmd_SetViewpos_f(gentity_t *ent)
{
  vec3_t origin, angles;
  char buffer[MAX_TOKEN_CHARS];
  int i;

  if (!g_cheats.integer)
  {
    trap_SendServerCommand(ent - g_entities, "print \"Cheats are not enabled on this server.\n\"");
    return;
  }

  if (trap_Argc() != 5)
  {
    trap_SendServerCommand(ent - g_entities, va("print \"usage: setviewpos x y z yaw\n\""));
    return;
  }

  VectorClear(angles);

  for(i = 0;i < 3;i++)
  {
    trap_Argv(i + 1, buffer, sizeof(buffer));
    origin[i] = atof(buffer);
  }

  trap_Argv(4, buffer, sizeof(buffer));
  angles[YAW] = atof(buffer);

  TeleportPlayer(ent, origin, angles);
}


#define AS_OVER_RT3 ((ALIENSENSE_RANGE*0.5f)/M_ROOT3)

static qbool
G_RoomForClassChange(gentity_t *ent, pClass_t class, vec3_t newOrigin)
{
  vec3_t fromMins, fromMaxs;
  vec3_t toMins, toMaxs;
  vec3_t temp;
  trace_t tr;
  float nudgeHeight;
  float maxHorizGrowth;
  pClass_t oldClass = ent->client->ps.stats[STAT_PCLASS];

  BG_FindBBoxForClass(oldClass, fromMins, fromMaxs, NULL, NULL, NULL);
  BG_FindBBoxForClass(class, toMins, toMaxs, NULL, NULL, NULL);

  VectorCopy(ent->s.origin, newOrigin);

  //find max x/y diff
  maxHorizGrowth = toMaxs[0] - fromMaxs[0];

  if (toMaxs[1] - fromMaxs[1] > maxHorizGrowth)
  {
    maxHorizGrowth = toMaxs[1] - fromMaxs[1];
  }

  if (toMins[0] - fromMins[0] > -maxHorizGrowth)
  {
    maxHorizGrowth = -(toMins[0] - fromMins[0]);
  }

  if (toMins[1] - fromMins[1] > -maxHorizGrowth)
  {
    maxHorizGrowth = -(toMins[1] - fromMins[1]);
  }

  if (maxHorizGrowth > 0.0f)
  {
    //test by moving the player up the max required on a 60 degree slope
    nudgeHeight = maxHorizGrowth * 2.0f;
  }
  else
  {
    //player is shrinking, so there's no need to nudge them upwards
    nudgeHeight = 0.0f;
  }

  //find what the new origin would be on a level surface
  newOrigin[2] += fabs(toMins[2]) - fabs(fromMins[2]);

  //compute a place up in the air to start the real trace
  VectorCopy(newOrigin, temp);
  temp[2] += nudgeHeight;
  trap_Trace(&tr, newOrigin, toMins, toMaxs, temp, ent->s.number, MASK_PLAYERSOLID);

  //trace down to the ground so that we can evolve on slopes
  VectorCopy(newOrigin, temp);
  temp[2] += (nudgeHeight * tr.fraction);
  trap_Trace(&tr, temp, toMins, toMaxs, newOrigin, ent->s.number, MASK_PLAYERSOLID);
  VectorCopy(tr.endpos, newOrigin);

  //make REALLY sure
  trap_Trace(&tr, newOrigin, toMins, toMaxs, newOrigin, ent->s.number, MASK_PLAYERSOLID);

  //check there is room to evolve
  if (!tr.startsolid && tr.fraction == 1.0f)
  {
    return qtrue;
  }

  return qfalse;
}

/*
=================
Cmd_Class_f
=================
*/
static void
Cmd_Class_f(gentity_t *ent)
{
  char s[MAX_TOKEN_CHARS];
  int clientNum;
  int i;
  vec3_t infestOrigin;
  pClass_t currentClass = ent->client->pers.classSelection;
  pClass_t newClass;
  int numLevels;
  int entityList[MAX_GENTITIES];
  vec3_t range = {AS_OVER_RT3, AS_OVER_RT3, AS_OVER_RT3};
  vec3_t mins, maxs;
  int num;
  gentity_t *other;

  if (ent->client->ps.stats[STAT_HEALTH] <= 0)
  {
    return;
  }

  clientNum = ent->client - level.clients;
  trap_Argv(1, s, sizeof(s));
  newClass = BG_FindClassNumForName(s);

  if (ent->client->sess.sessionTeam == TEAM_SPECTATOR)
  {
    if (ent->client->sess.spectatorState == SPECTATOR_FOLLOW)
    {
      G_StopFollowing(ent);
    }

    if (ent->client->pers.teamSelection == PTE_ALIENS)
    {
      if (newClass != PCL_ALIEN_BUILDER0 && newClass != PCL_ALIEN_BUILDER0_UPG && newClass != PCL_ALIEN_LEVEL0)
      {
        trap_SendServerCommand(ent - g_entities, va("print \"You cannot spawn with class %s\n\"", s));
        return;
      } 
      
      if (!BG_ClassIsAllowed(newClass))
      {
        trap_SendServerCommand(ent - g_entities, va("print \"Class %s is not allowed\n\"", s));
        return;
      }
      
      if (!BG_FindStagesForClass(newClass, g_alienStage.integer))
      {
        trap_SendServerCommand(ent - g_entities, va("print \"Class %s not allowed at stage %d\n\"", s, g_alienStage.integer + 1));
        return;
      }

      //spawn from an egg
      if (G_PushSpawnQueue(&level.alienSpawnQueue, clientNum))
      {
        ent->client->pers.classSelection = newClass;
        ent->client->ps.stats[STAT_PCLASS] = newClass;
      }
    }
    else if (ent->client->pers.teamSelection == PTE_HUMANS)
    {
      //set the item to spawn with
      if (!Q_stricmp(s, BG_FindNameForWeapon(WP_MACHINEGUN)) && BG_WeaponIsAllowed(WP_MACHINEGUN))
      {
        ent->client->pers.humanItemSelection = WP_MACHINEGUN;
      }
      else if (!Q_stricmp(s, BG_FindNameForWeapon(WP_HBUILD)) && BG_WeaponIsAllowed(WP_HBUILD))
      {
        ent->client->pers.humanItemSelection = WP_HBUILD;
      }
      else if (!Q_stricmp(s, BG_FindNameForWeapon(WP_HBUILD2)) && BG_WeaponIsAllowed(WP_HBUILD2) && BG_FindStagesForWeapon(WP_HBUILD2, g_humanStage.integer))
      {
        ent->client->pers.humanItemSelection = WP_HBUILD2;
      }
      else
      {
        trap_SendServerCommand(ent - g_entities, "print \"Unknown starting item\n\"");
        return;
      }

      //spawn from a telenode
      if (G_PushSpawnQueue(&level.humanSpawnQueue, clientNum))
      {
        ent->client->pers.classSelection = PCL_HUMAN;
        ent->client->ps.stats[STAT_PCLASS] = PCL_HUMAN;
      }
    }

    return;
  }

  if (ent->health <= 0)
  {
    return;
  }

  if (ent->client->pers.teamSelection == PTE_ALIENS && !(ent->client->ps.stats[STAT_STATE] & SS_INFESTING) && !(ent->client->ps.stats[STAT_STATE] & SS_HOVELING))
  {
    if (newClass == PCL_NONE)
    {
      trap_SendServerCommand(ent - g_entities, "print \"Unknown class\n\"");
      return;
    }

    //if we are not currently spectating, we are attempting evolution
    if (ent->client->pers.classSelection != PCL_NONE)
    {
      if ((ent->client->ps.stats[STAT_STATE] & SS_WALLCLIMBING) || (ent->client->ps.stats[STAT_STATE] & SS_WALLCLIMBINGCEILING))
      {
        trap_SendServerCommand(ent - g_entities, "print \"You cannot evolve while wallwalking\n\"");
        return;
      }

      //check there are no humans nearby
      VectorAdd(ent->client->ps.origin, range, maxs);
      VectorSubtract(ent->client->ps.origin, range, mins);

      num = trap_EntitiesInBox(mins, maxs, entityList, MAX_GENTITIES);
      for(i = 0;i < num;i++)
      {
        other = &g_entities[entityList[i]];

        if ((other->client && other->client->ps.stats[STAT_PTEAM] == PTE_HUMANS) || (other->s.eType == ET_BUILDABLE && other->biteam == BIT_HUMANS))
        {
          G_TriggerMenu(clientNum, MN_A_TOOCLOSE);
          return;
        }
      }

      if (!level.overmindPresent)
      {
        G_TriggerMenu(clientNum, MN_A_NOOVMND_EVOLVE);
        return;
      }

      //guard against selling the HBUILD weapons exploit
      if (ent->client->sess.sessionTeam != TEAM_SPECTATOR && (currentClass == PCL_ALIEN_BUILDER0 || currentClass == PCL_ALIEN_BUILDER0_UPG) && ent->client->ps.stats[STAT_MISC] > 0)
      {
        trap_SendServerCommand(ent - g_entities, va("print \"You cannot evolve until build timer expires\n\""));
        return;
      }

      numLevels = BG_ClassCanEvolveFromTo(currentClass, newClass, (short)ent->client->ps.persistant[PERS_CREDIT], 0);

      if (G_RoomForClassChange(ent, newClass, infestOrigin))
      {
        //...check we can evolve to that class
        if (numLevels >= 0 && BG_FindStagesForClass(newClass, g_alienStage.integer) && BG_ClassIsAllowed(newClass))
        {
          ent->client->pers.evolveHealthFraction = (float)ent->client->ps.stats[STAT_HEALTH] / (float)BG_FindHealthForClass(currentClass);

          if (ent->client->pers.evolveHealthFraction < 0.0f)
          {
            ent->client->pers.evolveHealthFraction = 0.0f;
          }
          else if (ent->client->pers.evolveHealthFraction > 1.0f)
          {
            ent->client->pers.evolveHealthFraction = 1.0f;
          }

          //remove credit
          G_AddCreditToClient(ent->client, -(short)numLevels, qtrue);
          ent->client->pers.classSelection = newClass;
          ClientUserinfoChanged(clientNum);
          VectorCopy(infestOrigin, ent->s.pos.trBase);
          ClientSpawn(ent, ent, ent->s.pos.trBase, ent->s.apos.trBase);
          return;
        }

        trap_SendServerCommand(ent - g_entities, "print \"You cannot evolve from your current class\n\"");
        return;
      }

      G_TriggerMenu(clientNum, MN_A_NOEROOM);
      return;
    }

    if (ent->client->pers.teamSelection == PTE_HUMANS)
    {
      //humans cannot use this command whilst alive
      if (ent->client->pers.classSelection != PCL_NONE)
      {
        trap_SendServerCommand(ent - g_entities, va("print \"You must be dead to use the class command\n\""));
        return;
      }

      ent->client->pers.classSelection = ent->client->ps.stats[STAT_PCLASS] = PCL_HUMAN;

      //set the item to spawn with
      if (!Q_stricmp(s, BG_FindNameForWeapon(WP_MACHINEGUN)) && BG_WeaponIsAllowed(WP_MACHINEGUN))
      {
        ent->client->pers.humanItemSelection = WP_MACHINEGUN;
      }
      else if (!Q_stricmp(s, BG_FindNameForWeapon(WP_HBUILD)) && BG_WeaponIsAllowed(WP_HBUILD))
      {
        ent->client->pers.humanItemSelection = WP_HBUILD;
      }
      else if (!Q_stricmp(s, BG_FindNameForWeapon(WP_HBUILD2)) && BG_WeaponIsAllowed(WP_HBUILD2) && BG_FindStagesForWeapon(WP_HBUILD2, g_humanStage.integer))
      {
        ent->client->pers.humanItemSelection = WP_HBUILD2;
      }
      else
      {
        ent->client->pers.classSelection = PCL_NONE;
        trap_SendServerCommand(ent - g_entities, va("print \"Unknown starting item\n\""));
        return;
      }

      G_PushSpawnQueue(&level.humanSpawnQueue, clientNum);
    }
  }
}


/*
=================
Cmd_Destroy_f
=================
*/
static void
Cmd_Destroy_f(gentity_t *ent, qbool deconstruct)
{
  vec3_t forward, end;
  trace_t tr;
  gentity_t *traceEnt;

  if (ent->client->ps.stats[STAT_STATE] & SS_HOVELING)
  {
    G_Damage(ent->client->hovel, ent, ent, forward, ent->s.origin, 10000, 0, MOD_SUICIDE);
  }

  if (!(ent->client->ps.stats[STAT_STATE] & SS_INFESTING))
  {
    AngleVectors(ent->client->ps.viewangles, forward, NULL, NULL);
    VectorMA(ent->client->ps.origin, 100, forward, end);

    trap_Trace(&tr, ent->client->ps.origin, NULL, NULL, end, ent->s.number, MASK_PLAYERSOLID);
    traceEnt = &g_entities[tr.entityNum];

    if (tr.fraction < 1.0f && (traceEnt->s.eType == ET_BUILDABLE) && (traceEnt->biteam == ent->client->pers.teamSelection) && ((ent->client->ps.weapon >= WP_ABUILD) && (ent->client->ps.weapon <= WP_HBUILD)))
    {
      //Don't allow destruction of hovel with granger inside
      if (traceEnt->s.modelindex == BA_A_HOVEL && traceEnt->active)
      {
        return;
      }

      //Don't allow destruction of buildables that cannot be rebuilt
      if (level.suddenDeath == qtrue && traceEnt->health > 0 && ((g_suddenDeathMode.integer == SDMODE_SELECTIVE && !BG_FindReplaceableTestForBuildable(traceEnt->s.modelindex)) || (g_suddenDeathMode.integer == SDMODE_BP && BG_FindBuildPointsForBuildable(traceEnt->s.modelindex)) || g_suddenDeathMode.integer == SDMODE_NO_BUILD))
      {
        trap_SendServerCommand(ent - g_entities, "print \"During Sudden Death you can only decon buildings that can be rebuilt\n\"");
        return;
      }

      if (ent->client->ps.stats[STAT_MISC] > 0)
      {
        G_AddEvent(ent, EV_BUILD_DELAY, ent->client->ps.clientNum);
        return;
      }

      if (!deconstruct)
      {
        G_Damage(traceEnt, ent, ent, forward, tr.endpos, 10000, 0, MOD_SUICIDE);
      }
      else
      {
        G_FreeEntity(traceEnt);
      }

      ent->client->ps.stats[STAT_MISC] += BG_FindBuildDelayForWeapon(ent->s.weapon) >> 2;
    }
  }
}


/*
=================
Cmd_ActivateItem_f

Activate an item
=================
*/
static void
Cmd_ActivateItem_f(gentity_t *ent)
{
  char s[MAX_TOKEN_CHARS];
  int upgrade, weapon;

  trap_Argv(1, s, sizeof(s));
  upgrade = BG_FindUpgradeNumForName(s);
  weapon = BG_FindWeaponNumForName(s);

  if (ent->client->pers.teamSelection != PTE_HUMANS)
  {
    return;
  }

  if (ent->client->pers.classSelection == PCL_NONE)
  {
    return;
  }

  if (upgrade != UP_NONE && BG_InventoryContainsUpgrade(upgrade, ent->client->ps.stats))
  {
    BG_ActivateUpgrade(upgrade, ent->client->ps.stats);
  }
  else if (weapon != WP_NONE && BG_InventoryContainsWeapon(weapon, ent->client->ps.stats))
  {
    G_ForceWeaponChange(ent, weapon);
  }
  else
  {
    trap_SendServerCommand(ent - g_entities, va("print \"You don't have the %s\n\"", s));
  }
}


/*
=================
Cmd_DeActivateItem_f

Deactivate an item
=================
*/
static void
Cmd_DeActivateItem_f(gentity_t *ent)
{
  char s[MAX_TOKEN_CHARS];
  int upgrade;

  trap_Argv(1, s, sizeof(s));
  upgrade = BG_FindUpgradeNumForName(s);

  if (ent->client->pers.teamSelection != PTE_HUMANS)
  {
    return;
  }

  if (ent->client->pers.classSelection == PCL_NONE)
  {
    return;
  }

  if (BG_InventoryContainsUpgrade(upgrade, ent->client->ps.stats))
  {
    BG_DeactivateUpgrade(upgrade, ent->client->ps.stats);
  }
  else
  {
    trap_SendServerCommand(ent - g_entities, va("print \"You don't have the %s\n\"", s));
  }
}


/*
=================
Cmd_ToggleItem_f
=================
*/
static void
Cmd_ToggleItem_f(gentity_t *ent)
{
  char  s[MAX_TOKEN_CHARS];
  int   upgrade, weapon;

  trap_Argv(1, s, sizeof(s));
  upgrade = BG_FindUpgradeNumForName(s);
  weapon = BG_FindWeaponNumForName(s);

  if (ent->client->pers.teamSelection != PTE_HUMANS)
  {
    return;
  }

  if (weapon != WP_NONE)
  {
    //special case to allow switching between
    //the blaster and the primary weapon

    if (ent->client->ps.weapon != WP_BLASTER)
    {
      weapon = WP_BLASTER;
    }
    else
    {
      weapon = WP_NONE;
    }

    G_ForceWeaponChange(ent, weapon);
  }
  else if (BG_InventoryContainsUpgrade(upgrade, ent->client->ps.stats))
  {
    if (BG_UpgradeIsActive(upgrade, ent->client->ps.stats))
    {
      BG_DeactivateUpgrade(upgrade, ent->client->ps.stats);
    }
    else
    {
      BG_ActivateUpgrade(upgrade, ent->client->ps.stats);
    }
  }
  else
  {
    trap_SendServerCommand(ent - g_entities, va("print \"You don't have the %s\n\"", s));
  }
}


/*
=================
Cmd_Buy_f
=================
*/
static void
Cmd_Buy_f(gentity_t *ent)
{
  char s[MAX_TOKEN_CHARS];
  int i;
  int weapon, upgrade, numItems = 0;
  int maxAmmo, maxClips;
  qbool buyingEnergyAmmo = qfalse;
  qbool hasEnergyWeapon = qfalse;

  for(i = UP_NONE;i < UP_NUM_UPGRADES;i++)
  {
    if (BG_InventoryContainsUpgrade(i, ent->client->ps.stats))
    {
      numItems++;
    }
  }

  for(i = WP_NONE;i < WP_NUM_WEAPONS;i++)
  {
    if (BG_InventoryContainsWeapon(i, ent->client->ps.stats))
    {
      if (BG_FindUsesEnergyForWeapon(i))
      {
        hasEnergyWeapon = qtrue;
      }

      numItems++;
    }
  }

  trap_Argv(1, s, sizeof(s));

  //aliens don't buy stuff
  if (ent->client->pers.teamSelection != PTE_HUMANS)
  {
    return;
  }

  weapon = BG_FindWeaponNumForName(s);
  upgrade = BG_FindUpgradeNumForName(s);

  //special case to keep norf happy
  if (weapon == WP_NONE && upgrade == UP_AMMO)
  {
    buyingEnergyAmmo = hasEnergyWeapon;
  }

  if (buyingEnergyAmmo)
  {
    //no armoury nearby
    if (!G_BuildableRange(ent->client->ps.origin, 100, BA_H_REACTOR) && !G_BuildableRange(ent->client->ps.origin, 100, BA_H_REPEATER) && !G_BuildableRange(ent->client->ps.origin, 100, BA_H_ARMOURY))
    {
      trap_SendServerCommand(ent - g_entities, va("print \"You must be near a reactor, repeater or armoury\n\""));
      return;
    }
  }
  else
  {
    //no armoury nearby
    if (!G_BuildableRange(ent->client->ps.origin, 100, BA_H_ARMOURY))
    {
      trap_SendServerCommand(ent - g_entities, va("print \"You must be near a powered armoury\n\""));
      return;
    }
  }

  if (weapon != WP_NONE)
  {
    //already got this?
    if (BG_InventoryContainsWeapon(weapon, ent->client->ps.stats))
    {
      G_TriggerMenu(ent->client->ps.clientNum, MN_H_ITEMHELD);
      return;
    }

    //can afford this?
    if (BG_FindPriceForWeapon(weapon) > (short)ent->client->ps.persistant[PERS_CREDIT])
    {
      G_TriggerMenu(ent->client->ps.clientNum, MN_H_NOFUNDS);
      return;
    }

    //have space to carry this?
    if (BG_FindSlotsForWeapon(weapon) & ent->client->ps.stats[STAT_SLOTS])
    {
      G_TriggerMenu(ent->client->ps.clientNum, MN_H_NOSLOTS);
      return;
    }

    if (BG_FindTeamForWeapon(weapon) != WUT_HUMANS)
    {
      //shouldn't need a fancy dialog
      trap_SendServerCommand(ent - g_entities, va("print \"You can't buy alien items\n\""));
      return;
    }

    //are we /allowed/ to buy this?
    if (!BG_FindPurchasableForWeapon(weapon))
    {
      trap_SendServerCommand(ent - g_entities, va("print \"You can't buy this item\n\""));
      return;
    }

    //are we /allowed/ to buy this?
    if (!BG_FindStagesForWeapon(weapon, g_humanStage.integer) || !BG_WeaponIsAllowed(weapon))
    {
      trap_SendServerCommand(ent - g_entities, va("print \"You can't buy this item\n\""));
      return;
    }

    //add to inventory
    BG_AddWeaponToInventory(weapon, ent->client->ps.stats);
    BG_FindAmmoForWeapon(weapon, &maxAmmo, &maxClips);

    if (BG_FindUsesEnergyForWeapon(weapon) && BG_InventoryContainsUpgrade(UP_BATTPACK, ent->client->ps.stats))
    {
      maxAmmo = (int)((float)maxAmmo * BATTPACK_MODIFIER);
    }

    BG_PackAmmoArray(weapon, ent->client->ps.ammo, ent->client->ps.powerups, maxAmmo, maxClips);

    G_ForceWeaponChange(ent, weapon);

    //set build delay/pounce etc to 0
    ent->client->ps.stats[STAT_MISC] = 0;

    //subtract from funds
    G_AddCreditToClient(ent->client, -(short)BG_FindPriceForWeapon(weapon), qfalse);
  }
  else if (upgrade != UP_NONE)
  {
    //already got this?
    if (BG_InventoryContainsUpgrade(upgrade, ent->client->ps.stats))
    {
      G_TriggerMenu(ent->client->ps.clientNum, MN_H_ITEMHELD);
      return;
    }

    //can afford this?
    if (BG_FindPriceForUpgrade(upgrade) > (short)ent->client->ps.persistant[PERS_CREDIT])
    {
      G_TriggerMenu(ent->client->ps.clientNum, MN_H_NOFUNDS);
      return;
    }

    //have space to carry this?
    if (BG_FindSlotsForUpgrade(upgrade) & ent->client->ps.stats[STAT_SLOTS])
    {
      G_TriggerMenu(ent->client->ps.clientNum, MN_H_NOSLOTS);
      return;
    }

    if (BG_FindTeamForUpgrade(upgrade) != WUT_HUMANS)
    {
      //shouldn't need a fancy dialog
      trap_SendServerCommand(ent - g_entities, va("print \"You can't buy alien items\n\""));
      return;
    }

    //are we /allowed/ to buy this?
    if (!BG_FindPurchasableForUpgrade(upgrade))
    {
      trap_SendServerCommand(ent - g_entities, va("print \"You can't buy this item\n\""));
      return;
    }

    //are we /allowed/ to buy this?
    if (!BG_FindStagesForUpgrade(upgrade, g_humanStage.integer) || !BG_UpgradeIsAllowed(upgrade))
    {
      trap_SendServerCommand(ent - g_entities, va("print \"You can't buy this item\n\""));
      return;
    }

    if (upgrade == UP_BATTLESUIT && ent->client->ps.pm_flags & PMF_DUCKED)
    {
      trap_SendServerCommand(ent - g_entities, va("print \"You can't buy this item while crouching\n\""));
      return;
    }

    if (upgrade == UP_AMMO)
    {
      G_GiveClientMaxAmmo(ent, buyingEnergyAmmo);
    }
    else
    {
      //add to inventory
      BG_AddUpgradeToInventory(upgrade, ent->client->ps.stats);
    }

    if (upgrade == UP_BATTPACK)
    {
      G_GiveClientMaxAmmo(ent, qtrue);
    }

    //subtract from funds
    G_AddCreditToClient(ent->client, -(short)BG_FindPriceForUpgrade(upgrade), qfalse);
  }
  else
  {
    trap_SendServerCommand(ent - g_entities, va("print \"Unknown item\n\""));
  }

  if (trap_Argc() >= 2)
  {
    trap_Argv(2, s, sizeof(s));

    //retrigger the armoury menu
    if (!Q_stricmp(s, "retrigger"))
    {
      ent->client->retriggerArmouryMenu = level.framenum + RAM_FRAMES;
    }
  }

  //update ClientInfo
  ClientUserinfoChanged(ent->client->ps.clientNum);
}


/*
=================
Cmd_Sell_f
=================
*/
static void
Cmd_Sell_f(gentity_t *ent)
{
  char s[MAX_TOKEN_CHARS];
  int i;
  int weapon, upgrade;

  trap_Argv(1, s, sizeof(s));

  //aliens don't sell stuff
  if (ent->client->pers.teamSelection != PTE_HUMANS)
  {
    return;
  }

  //no armoury nearby
  if (!G_BuildableRange(ent->client->ps.origin, 100, BA_H_ARMOURY))
  {
    trap_SendServerCommand(ent - g_entities, va("print \"You must be near a powered armoury\n\""));
    return;
  }

  weapon = BG_FindWeaponNumForName(s);
  upgrade = BG_FindUpgradeNumForName(s);

  if (weapon != WP_NONE)
  {
    //are we /allowed/ to sell this?
    if (!BG_FindPurchasableForWeapon(weapon))
    {
      trap_SendServerCommand(ent - g_entities, va("print \"You can't sell this weapon\n\""));
      return;
    }

    //remove weapon if carried
    if (BG_InventoryContainsWeapon(weapon, ent->client->ps.stats))
    {
      //guard against selling the HBUILD weapons exploit
      if ((weapon == WP_HBUILD || weapon == WP_HBUILD2) && ent->client->ps.stats[STAT_MISC] > 0)
      {
        trap_SendServerCommand(ent - g_entities, va("print \"Cannot sell until build timer expires\n\""));
        return;
      }

      BG_RemoveWeaponFromInventory(weapon, ent->client->ps.stats);

      //add to funds
      G_AddCreditToClient(ent->client, (short)BG_FindPriceForWeapon(weapon), qfalse);
    }

    //if we have this weapon selected, force a new selection
    if (weapon == ent->client->ps.weapon)
    {
      G_ForceWeaponChange(ent, WP_NONE);
    }
  }
  else if (upgrade != UP_NONE)
  {
    //are we /allowed/ to sell this?
    if (!BG_FindPurchasableForUpgrade(upgrade))
    {
      trap_SendServerCommand(ent - g_entities, va("print \"You can't sell this item\n\""));
      return;
    }

    //remove upgrade if carried
    if (BG_InventoryContainsUpgrade(upgrade, ent->client->ps.stats))
    {
      BG_RemoveUpgradeFromInventory(upgrade, ent->client->ps.stats);

      if (upgrade == UP_BATTPACK)
      {
        G_GiveClientMaxAmmo(ent, qtrue);
      }

      //add to funds
      G_AddCreditToClient(ent->client, (short)BG_FindPriceForUpgrade(upgrade), qfalse);
    }
  }
  else if (!Q_stricmp(s, "weapons"))
  {
    for(i = WP_NONE + 1;i < WP_NUM_WEAPONS;i++)
    {
      //guard against selling the HBUILD weapons exploit
      if ((i == WP_HBUILD || i == WP_HBUILD2) && ent->client->ps.stats[STAT_MISC] > 0)
      {
        trap_SendServerCommand(ent - g_entities, va("print \"Cannot sell until build timer expires\n\""));
        continue;
      }

      if (BG_InventoryContainsWeapon(i, ent->client->ps.stats) && BG_FindPurchasableForWeapon(i))
      {
        BG_RemoveWeaponFromInventory(i, ent->client->ps.stats);

        //add to funds
        G_AddCreditToClient(ent->client, (short)BG_FindPriceForWeapon(i), qfalse);
      }

      //if we have this weapon selected, force a new selection
      if (i == ent->client->ps.weapon)
      {
        G_ForceWeaponChange(ent, WP_NONE);
      }
    }
  }
  else if (!Q_stricmp(s, "upgrades"))
  {
    for(i = UP_NONE + 1;i < UP_NUM_UPGRADES;i++)
    {
      //remove upgrade if carried
      if (BG_InventoryContainsUpgrade(i, ent->client->ps.stats) && BG_FindPurchasableForUpgrade(i))
      {
        BG_RemoveUpgradeFromInventory(i, ent->client->ps.stats);

        if (i == UP_BATTPACK)
        {
          int j;

          //remove energy
          for(j = WP_NONE;j < WP_NUM_WEAPONS;j++)
          {
            if (BG_InventoryContainsWeapon(j, ent->client->ps.stats) && BG_FindUsesEnergyForWeapon(j) && !BG_FindInfinteAmmoForWeapon(j))
            {
              BG_PackAmmoArray(j, ent->client->ps.ammo, ent->client->ps.powerups, 0, 0);
            }
          }
        }

        //add to funds
        G_AddCreditToClient(ent->client, (short)BG_FindPriceForUpgrade(i), qfalse);
      }
    }
  }
  else
  {
    trap_SendServerCommand(ent - g_entities, va("print \"Unknown item\n\""));
  }

  if (trap_Argc() >= 2)
  {
    trap_Argv(2, s, sizeof(s));

    //retrigger the armoury menu
    if (!Q_stricmp(s, "retrigger"))
    {
      ent->client->retriggerArmouryMenu = level.framenum + RAM_FRAMES;
    }
  }

  //update ClientInfo
  ClientUserinfoChanged(ent->client->ps.clientNum);
}


/*
=================
Cmd_Build_f
=================
*/
static void
Cmd_Build_f(gentity_t *ent)
{
  char s[MAX_TOKEN_CHARS];
  buildable_t buildable;
  float dist;
  vec3_t origin;
  pTeam_t team;

  trap_Argv(1, s, sizeof(s));

  buildable = BG_FindBuildNumForName(s);

  if (level.suddenDeath == qtrue)
  {
    if (g_suddenDeathMode.integer == SDMODE_SELECTIVE)
    {
      if (!BG_FindReplaceableTestForBuildable(buildable))
      {
        trap_SendServerCommand(ent - g_entities, "print \"This building type cannot be rebuilt during Sudden Death\n\"");
        return;
      }

      if (G_itemExists(buildable))
      {
        trap_SendServerCommand(ent - g_entities, "print \"You can only rebuild one of each type of rebuildable building during Sudden Death.\n\"");
        return;
      }
    }
    else if (g_suddenDeathMode.integer == SDMODE_NO_BUILD)
    {
      trap_SendServerCommand(ent - g_entities, "print \"Building is not allowed during Sudden Death\n\"");
      return;
    }
  }

  team = ent->client->ps.stats[STAT_PTEAM];

  if (buildable != BA_NONE && ((1 << ent->client->ps.weapon) & BG_FindBuildWeaponForBuildable(buildable)) && !(ent->client->ps.stats[STAT_STATE] & SS_INFESTING) && !(ent->client->ps.stats[STAT_STATE] & SS_HOVELING) && BG_BuildableIsAllowed(buildable) && ((team == PTE_ALIENS && BG_FindStagesForBuildable(buildable, g_alienStage.integer)) || (team == PTE_HUMANS && BG_FindStagesForBuildable(buildable, g_humanStage.integer))))
  {
    dist = BG_FindBuildDistForClass(ent->client->ps.stats[STAT_PCLASS]);

    //these are the errors displayed when the builder first selects something to use
    switch(G_itemFits(ent, buildable, dist, origin))
    {
      case
      IBE_NONE:

      case
      IBE_TNODEWARN:

      case
      IBE_RPTWARN:

      case
      IBE_RPTWARN2:

      case
      IBE_SPWNWARN:

      case
      IBE_NOROOM:

      case
      IBE_NORMAL:

      case
      IBE_HOVELEXIT:
        ent->client->ps.stats[STAT_BUILDABLE] = (buildable | SB_VALID_TOGGLEBIT);
        break;

      case
      IBE_NOASSERT:
        G_TriggerMenu(ent->client->ps.clientNum, MN_A_NOASSERT);
        break;

      case
      IBE_NOOVERMIND:
        G_TriggerMenu(ent->client->ps.clientNum, MN_A_NOOVMND);
        break;

      case
      IBE_OVERMIND:
        G_TriggerMenu(ent->client->ps.clientNum, MN_A_OVERMIND);
        break;

      case
      IBE_REACTOR:
        G_TriggerMenu(ent->client->ps.clientNum, MN_H_REACTOR);
        break;

      case
      IBE_REPEATER:
        G_TriggerMenu(ent->client->ps.clientNum, MN_H_REPEATER);
        break;

      case
      IBE_NOPOWER:
        G_TriggerMenu(ent->client->ps.clientNum, MN_H_NOPOWER);
        break;

      case
      IBE_NOCREEP:
        G_TriggerMenu(ent->client->ps.clientNum, MN_A_NOCREEP);
        break;

      case
      IBE_NODCC:
        G_TriggerMenu(ent->client->ps.clientNum, MN_H_NODCC);
        break;

      default:
        break;
    }
  }
  else
  {
    trap_SendServerCommand(ent - g_entities, "print \"Cannot build this item\n\"");
  }
}


/*
=================
Cmd_Boost_f
=================
*/
static void
Cmd_Boost_f(gentity_t *ent)
{
  if (BG_InventoryContainsUpgrade(UP_JETPACK, ent->client->ps.stats) && BG_UpgradeIsActive(UP_JETPACK, ent->client->ps.stats))
  {
    return;
  }

  if (ent->client->pers.cmd.buttons & BUTTON_WALKING)
  {
    return;
  }

  if ((ent->client->ps.stats[STAT_PTEAM] == PTE_HUMANS) && (ent->client->ps.stats[STAT_STAMINA] > 0))
  {
    ent->client->ps.stats[STAT_STATE] |= SS_SPEEDBOOST;
  }
}
 
 

/*
=================
Cmd_Reload_f
=================
*/
static void
Cmd_Reload_f(gentity_t *ent)
{
  if (ent->client->ps.weaponstate != WEAPON_RELOADING)
  {
    ent->client->ps.pm_flags |= PMF_WEAPON_RELOAD;
  }
}


/*
=================
G_StopFollowing

If the client being followed leaves the game, or you just want to drop
to free floating spectator mode
=================
*/
void
G_StopFollowing(gentity_t *ent)
{
  ent->client->ps.persistant[PERS_TEAM] = TEAM_SPECTATOR;
  ent->client->sess.sessionTeam = TEAM_SPECTATOR;
  ent->client->sess.spectatorState = SPECTATOR_FREE;
  ent->client->sess.spectatorClient = -1;
  ent->client->ps.pm_flags &= ~PMF_FOLLOW;
  ent->client->ps.stats[STAT_PTEAM] = PTE_NONE;

  ent->client->ps.stats[STAT_STATE] &= ~SS_WALLCLIMBING;
  ent->client->ps.stats[STAT_STATE] &= ~SS_WALLCLIMBINGCEILING;
  ent->client->ps.eFlags &= ~EF_WALLCLIMB;
  ent->client->ps.viewangles[PITCH] = 0.0f;

  ent->client->ps.clientNum = ent - g_entities;

  CalculateRanks();
}

/*
=================
G_FollowNewClient

This was a really nice, elegant function. Then I fucked it up.
=================
*/
qbool
G_FollowNewClient(gentity_t *ent, int dir)
{
  int clientnum = ent->client->sess.spectatorClient;
  int original = clientnum;
  qbool selectAny = qfalse;

  if (dir > 1)
  {
    dir = 1;
  }
  else if (dir < -1)
  {
    dir = -1;
  }
  else if (dir == 0)
  {
    return qtrue;
  }

  if (ent->client->sess.sessionTeam != TEAM_SPECTATOR)
  {
    return qfalse;
  }

  //select any if no target exists
  if ((unsigned)clientnum >= level.maxclients)
  {
    clientnum = original = 0;
    selectAny = qtrue;
  }

  do
  {
    clientnum += dir;

    if (clientnum >= level.maxclients)
    {
      clientnum = 0;
    }

    if (clientnum < 0)
    {
      clientnum = level.maxclients - 1;
    }

    //avoid selecting existing follow target
    if (clientnum == original && !selectAny)
    {
      continue; //effectively break;
    }

    //can't follow self
    if (&level.clients[clientnum] == ent->client)
    {
      continue;
    }

    //can only follow connected clients
    if (level.clients[clientnum].pers.connected != CON_CONNECTED)
    {
      continue;
    }

    //can't follow another spectator
    if (level.clients[clientnum].sess.sessionTeam == TEAM_SPECTATOR)
    {
      continue;
    }

    //this is good, we can use it
    ent->client->sess.spectatorClient = clientnum;
    ent->client->sess.spectatorState = SPECTATOR_FOLLOW;
    return qtrue;

  }
  while(clientnum != original);

  return qfalse;
}


/*
=================
Cmd_Follow_f
=================
*/
void
Cmd_Follow_f(gentity_t *ent, qbool toggle)
{
  int i;
  char arg[MAX_TOKEN_CHARS];

  if (trap_Argc() != 2 || toggle)
  {
    if (ent->client->sess.spectatorState == SPECTATOR_FOLLOW)
    {
      G_StopFollowing(ent);
    }
    else if (ent->client->sess.spectatorState == SPECTATOR_FREE)
    {
      G_FollowNewClient(ent, 1);
    }
  }
  else if (ent->client->sess.spectatorState == SPECTATOR_FREE)
  {
    trap_Argv(1, arg, sizeof(arg));
    i = G_ClientNumberFromString(ent, arg);

    if (i == -1)
    {
      return;
    }

    //can't follow self
    if (&level.clients[i] == ent->client)
    {
      return;
    }

    //can't follow another spectator
    if (level.clients[i].sess.sessionTeam == TEAM_SPECTATOR)
    {
      return;
    }

    //first set them to spectator
    if (ent->client->sess.sessionTeam != TEAM_SPECTATOR)
    {
      return;
    }

    ent->client->sess.spectatorState = SPECTATOR_FOLLOW;
    ent->client->sess.spectatorClient = i;
  }
}


/*
=================
Cmd_FollowCycle_f
=================
*/
static void
Cmd_FollowCycle_f(gentity_t *ent, int dir)
{
  //won't work unless spectating
  if (ent->client->sess.spectatorState == SPECTATOR_NOT)
  {
    return;
  }

  if (dir != 1 && dir != -1)
  {
    G_Error("Cmd_FollowCycle_f: bad dir %i", dir);
  }

  G_FollowNewClient(ent, dir);
}

/*
=================
Cmd_PTRCVerify_f

Check a PTR code is valid
=================
*/
static void
Cmd_PTRCVerify_f(gentity_t *ent)
{
  connectionRecord_t *connection;
  char s[MAX_TOKEN_CHARS] = {0};
  int code;

  if (ent->client->pers.connection)
  {
    return;
  }

  trap_Argv(1, s, sizeof(s));

  if (s[0] == '\0')
  {
    return;
  }

  code = atoi(s);

  if (G_VerifyPTRC(code))
  {
    connection = G_FindConnectionForCode(code);

    //valid code
    if (connection->clientTeam != PTE_NONE)
    {
      trap_SendServerCommand(ent->client->ps.clientNum, "ptrcconfirm");
    }

    //restore mapping
    ent->client->pers.connection = connection;
  }
  else
  {
    //invalid code -- generate a new one
    connection = G_GenerateNewConnection(ent->client);

    if (connection)
    {
      trap_SendServerCommand(ent->client->ps.clientNum, va("ptrcissue %d", connection->ptrCode));
    }
  }
}


/*
=================
Cmd_PTRCRestore_f

Restore against a PTR code
=================
*/
static void
Cmd_PTRCRestore_f(gentity_t *ent)
{
  char s[MAX_TOKEN_CHARS] = {0};
  int code;
  connectionRecord_t *connection;

  trap_Argv(1, s, sizeof(s));

  if (s[0] == '\0')
  {
    return;
  }

  code = atoi(s);

  if (G_VerifyPTRC(code))
  {
    if (ent->client->pers.joinedATeam)
    {
      trap_SendServerCommand(ent - g_entities, "print \"You cannot use a PTR code after joining a team.\n\"");
    }
    else
    {
      //valid code
      connection = G_FindConnectionForCode(code);

      if (connection)
      {
        //set the correct team
        G_ChangeTeam(ent, connection->clientTeam);

        //set the correct credit
        ent->client->ps.persistant[PERS_CREDIT] = 0;
        G_AddCreditToClient(ent->client, connection->clientCredit, qtrue);
      }
    }
  }
  else
  {
    trap_SendServerCommand(ent - g_entities, va("print \"\"%d\" is not a valid PTR code.\n\"", code));
  }
}


/*
=================
Cmd_Test_f
=================
*/
static void
Cmd_Test_f(gentity_t *ent)
{
  if (!CheatsOk(ent))
  {
    return;
  }

/*  ent->client->ps.stats[STAT_STATE] |= SS_POISONCLOUDED;
  ent->client->lastPoisonCloudedTime = level.time;
  ent->client->lastPoisonCloudedClient = ent;
  G_SendCommandFromServer(ent->client->ps.clientNum, "poisoncloud");*/

/*  ent->client->ps.stats[STAT_STATE] |= SS_POISONED;
  ent->client->lastPoisonTime = level.time;
  ent->client->lastPoisonClient = ent;*/
}


/*
=================
ClientCommand
=================
*/
void
ClientCommand(int clientNum)
{
  gentity_t *ent;
  char cmd[MAX_TOKEN_CHARS];

  ent = g_entities + clientNum;

  if (!ent->client)
  {
    return;
  }

  trap_Argv(0, cmd, sizeof(cmd));

  if (ent->client->pers.connected != CON_CONNECTED)
  {
    if (ent->client->pers.connected == CON_CONNECTING)
    {
      if (Q_stricmp(cmd, "team") == 0 && !level.restarted)
      {
        Cmd_Team_f(ent); //early team override
      }
    }

    return; //not fully in game yet
  }

  if (Q_stricmp(cmd, "say") == 0)
  {
    Cmd_Say_f(ent, SAY_ALL, qfalse);
    return;
  }

  if (Q_stricmp(cmd, "say_team") == 0)
  {
    Cmd_Say_f(ent, SAY_TEAM, qfalse);
    return;
  }

  if (Q_stricmp(cmd, "tell") == 0)
  {
    Cmd_Tell_f(ent);
    return;
  }

  if (Q_stricmp(cmd, "score") == 0)
  {
    Cmd_Score_f(ent);
    return;
  }

  //ignore all other commands when at intermission
  if (level.intermissiontime)
  {
    Cmd_Say_f(ent, qfalse, qtrue);
    return;
  }

  if (Q_stricmp(cmd, "give") == 0)
  {
    Cmd_Give_f(ent);
  }
  else if (Q_stricmp(cmd, "god") == 0)
  {
    Cmd_God_f(ent);
  }
  else if (Q_stricmp(cmd, "notarget") == 0)
  {
    Cmd_Notarget_f(ent);
  }
  else if (Q_stricmp(cmd, "noclip") == 0)
  {
    Cmd_Noclip_f(ent);
  }
  else if (Q_stricmp(cmd, "kill") == 0)
  {
    Cmd_Kill_f(ent);
  }
  else if (Q_stricmp(cmd, "levelshot") == 0)
  {
    Cmd_LevelShot_f(ent);
  }
  else if (Q_stricmp(cmd, "team") == 0)
  {
    Cmd_Team_f(ent);
  }
  else if (Q_stricmp(cmd, "class") == 0)
  {
    Cmd_Class_f(ent);
  }
  else if (Q_stricmp(cmd, "build") == 0)
  {
    Cmd_Build_f(ent);
  }
  else if (Q_stricmp(cmd, "buy") == 0)
  {
    Cmd_Buy_f(ent);
  }
  else if (Q_stricmp(cmd, "sell") == 0)
  {
    Cmd_Sell_f(ent);
  }
  else if (Q_stricmp(cmd, "itemact") == 0)
  {
    Cmd_ActivateItem_f(ent);
  }
  else if (Q_stricmp(cmd, "itemdeact") == 0)
  {
    Cmd_DeActivateItem_f(ent);
  }
  else if (Q_stricmp(cmd, "itemtoggle") == 0)
  {
    Cmd_ToggleItem_f(ent);
  }
  else if (Q_stricmp(cmd, "destroy") == 0)
  {
    Cmd_Destroy_f(ent, qfalse);
  }
  else if (Q_stricmp(cmd, "deconstruct") == 0)
  {
    Cmd_Destroy_f(ent, qtrue);
  }
  else if (Q_stricmp(cmd, "reload") == 0)
  {
    Cmd_Reload_f(ent);
  }
  else if (Q_stricmp(cmd, "boost") == 0)
  {
    Cmd_Boost_f(ent);
  }
  else if (Q_stricmp(cmd, "where") == 0)
  {
    Cmd_Where_f(ent);
  }
  else if (Q_stricmp(cmd, "callvote") == 0)
  {
    Cmd_CallVote_f(ent);
  }
  else if (Q_stricmp(cmd, "vote") == 0)
  {
    Cmd_Vote_f(ent);
  }
  else if (Q_stricmp(cmd, "callteamvote") == 0)
  {
    Cmd_CallTeamVote_f(ent);
  }
  else if (Q_stricmp(cmd, "follow") == 0)
  {
    Cmd_Follow_f(ent, qfalse);
  }
  else if (Q_stricmp(cmd, "follownext") == 0)
  {
    Cmd_FollowCycle_f(ent, 1);
  }
  else if (Q_stricmp(cmd, "followprev") == 0)
  {
    Cmd_FollowCycle_f(ent, -1);
  }
  else if (Q_stricmp(cmd, "teamvote") == 0)
  {
    Cmd_TeamVote_f(ent);
  }
  else if (Q_stricmp(cmd, "setviewpos") == 0)
  {
    Cmd_SetViewpos_f(ent);
  }
  else if (Q_stricmp(cmd, "ptrcverify") == 0)
  {
    Cmd_PTRCVerify_f(ent);
  }
  else if (Q_stricmp(cmd, "ptrcrestore") == 0)
  {
    Cmd_PTRCRestore_f(ent);
  }
  else if (Q_stricmp(cmd, "test") == 0)
  {
    Cmd_Test_f(ent);
  }
  else
  {
    trap_SendServerCommand(clientNum, va("print \"unknown cmd %s\n\"", cmd));
  }
}
