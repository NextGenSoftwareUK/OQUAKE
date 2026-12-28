/* One campaign state per live dedicated-server seat. No client commands
 * accept a story event. The worker sees only immutable copies and the spool. */
#ifndef OASIS_RELAY_H
#define OASIS_RELAY_H
#if SDL_MAJOR_VERSION >= 3
typedef SDL_AtomicInt oq_signal;
#define oq_read	 SDL_GetAtomicInt
#define oq_write SDL_SetAtomicInt
#else
typedef SDL_atomic_t oq_signal;
#define oq_read	 SDL_AtomicGet
#define oq_write SDL_AtomicSet
#endif
typedef struct
{
	char		 root[1024], avatar[37], id[37];
	int64_t		 start, end;
	ow_rift_step step;
	oq_signal	 cancel, done;
} oq_relay_job;
typedef struct
{
	ow_defence	 hold;
	oq_relay_job job;
	SDL_Thread	*worker;
	int			 zone, shown;
	int64_t		 hint;
} oq_relay;
static oq_relay oq_relays[MAX_SCOREBOARD];

static int SDLCALL oq_relay_send (void *data)
{
	oq_relay_job *job = (oq_relay_job *)data;
	ow_rift		  event = {OW_OQUAKE, job->id, job->avatar, job->step, job->start, job->end, 0};
	int			  saved = 0;
	if (ow_queue_rift (job->root, &event))
	{
		for (int i = 0; i < 900 && !oq_read (&job->cancel); i++)
		{
			if (i % 10 == 0)
			{
				if (ow_rift_saved (job->root, &event, job->avatar))
				{
					saved = 1;
					break;
				}
				if (ow_rift_archive_matches (job->root, &event, job->avatar, "invalid") ||
					ow_rift_archive_matches (job->root, &event, job->avatar, "duplicate"))
					break;
			}
			SDL_Delay (100);
		}
	}
	oq_write (&job->done, saved ? 1 : -1);
	return 0;
}

static void oq_relay_reset (int index)
{
	if (index < 0 || index >= MAX_SCOREBOARD)
		return;
	oq_relay *r = &oq_relays[index];
	if (r->worker)
	{
		oq_write (&r->job.cancel, 1);
		SDL_WaitThread (r->worker, NULL);
	}
	memset (r, 0, sizeof (*r));
}

static void oq_relay_notice (int slot, const char *text)
{
	client_t *old = host_client;
	host_client = &svs.clients[slot];
	MSG_WriteByte (&host_client->message, svc_centerprint);
	MSG_WriteString (&host_client->message, text);
	host_client = old;
}

static void oq_relay_submit (int slot, ow_rift_step step, int64_t now)
{
	oq_relay   *r = &oq_relays[slot];
	const char *root = getenv ("OASIS_RANKED_ROUNDS");
	oq_seat	   *seat = &svs.clients[slot].oasis_seat;
	if (!root || !*root || strlen (root) >= sizeof (r->job.root) || r->worker || !seat->avatar[0] || seat->progress != (int)step || now < r->hint)
		return;
	oq_relay_job *job = &r->job;
	memset (job, 0, sizeof (*job));
	strcpy (job->root, root);
	strcpy (job->avatar, seat->avatar);
	job->step = step;
	job->start = job->end = now;
	if (step == OW_CELL_DEFENDED)
	{
		if (!r->hold.finished_utc || strcmp (r->hold.avatar, seat->avatar))
			return;
		strcpy (job->id, r->hold.event_id);
		job->start = r->hold.pickup_utc;
		job->end = r->hold.finished_utc;
	}
	else if (!oq_id (job->id))
		return;
	r->worker = SDL_CreateThread (oq_relay_send, "rift_receipt", job);
	r->hint = now + 2000;
	oq_relay_notice (slot, r->worker ? "Saving signal..." : "Signal unavailable. Try again.");
}

static int oq_relay_map (void)
{
	if (cls.state != ca_dedicated || !sv.active || sv.state != ss_active || svs.maxclients != 1 || deathmatch.value || sv.loadgame)
		return 0;
	const char *map = getenv ("OASIS_RIFT_MAP");
	return map && *map && !strcmp (map, sv.name);
}

static const char *oq_link_route (void)
{
	return oq_relay_map () ? "Our World > The Story\nNext Steps > Link Game" : "Our World > Sprints > Link Game";
}

static const char *oq_relay_goal (int progress)
{
	switch (progress)
	{
	case 1:
		return "Chapter 1  2/8\nStand on the central platform.\nUse the low walls for cover.";
	case 2:
		return "Chapter 1  3/8\nFit the cell into the glowing socket\non the wall beside the arch.";
	case 3:
		return "Chapter 1  4/8\nPower restored! Walk through the arch.";
	case 4:
		return "Chapter 1  5/8  -  Signal saved!\nWalk through the arch.\nNext: ODOOM > Delta Labs > Blue Door.";
	default:
		return "Gold door unconfirmed.\nCheck your phone and reconnect.";
	}
}

/* Read only this connection's confirmed progress. Do not issue another code,
 * reset the defence clock or resubmit a pending checkpoint. */
static const char *oq_link_reminder (int slot)
{
	if (!oq_relay_map () || slot != 0)
		return "Our World linked for this connection.";
	const oq_relay *relay = &oq_relays[slot];
	if (relay->worker)
		return "Saving signal. Wait for confirmation.";
	if (relay->hold.active)
		return "Defend the cell. Stay on the platform.";
	return oq_relay_goal (svs.clients[slot].oasis_seat.progress);
}

/* Suppress the ordinary trigger until an exact saved receipt authorizes exit. */
int SV_OasisRelayTouch (edict_t *player, edict_t *trigger)
{
	if (qcvm != &sv.qcvm || !trigger->v.targetname)
		return 0;
	const char *name = PR_GetString (trigger->v.targetname);
	if (!name || strncmp (name, "ow_relay_", 9))
		return 0;
	if (!oq_relay_map () || sv.paused || player->v.health <= 0 || player->v.deadflag != DEAD_NO)
		return 1;
	int slot = NUM_FOR_EDICT (player) - 1;
	if (slot < 0 || slot >= svs.maxclients || slot >= MAX_SCOREBOARD)
		return 1;
	client_t *p = &svs.clients[slot];
	if (!p->active || !p->spawned || !p->netconnection || p->edict != player)
		return 1;
	oq_relay *r = &oq_relays[slot];
	oq_seat	 *seat = &p->oasis_seat;
	int64_t	  now = oq_now_ms ();
	if (r->worker || r->hold.active || now < r->hint)
		return 1;
	if (!seat->progress)
	{
		oq_relay_notice (slot, seat->avatar[0] ? oq_relay_goal (0) : "Use cmd owlink to link Our World.");
		r->hint = now + 3000;
		return 1;
	}
	if (!strcmp (name, "ow_relay_exit") && seat->progress >= 4)
		return 0;
	if (!strcmp (name, "ow_relay_exit") && seat->progress == 3)
		oq_relay_submit (slot, OW_ESCAPED, now);
	else if (!strcmp (name, "ow_relay_socket") && seat->progress == 2)
		oq_relay_submit (slot, OW_POWERED, now);
	else if (!strcmp (name, "ow_relay_cell") && seat->progress == 1)
	{
		char id[37];
		if (oq_id (id) && ow_defence_begin (&r->hold, seat->avatar, id, now, (int64_t)(qcvm->time * 1000), 1, 0))
		{
			r->zone = NUM_FOR_EDICT (trigger);
			r->shown = -1;
		}
	}
	else
	{
		oq_relay_notice (slot, oq_relay_goal (seat->progress));
		r->hint = now + 2000;
	}
	return 1;
}

static void oq_relay_frame (void)
{
	if (!oq_relay_map () || qcvm != &sv.qcvm || sv.paused)
		return;
	for (int i = 0; i < svs.maxclients && i < MAX_SCOREBOARD; i++)
	{
		oq_relay *r = &oq_relays[i];
		if (!r->worker && !r->hold.active)
			continue;
		client_t *p = &svs.clients[i];
		if (!p->active || !p->spawned || !p->netconnection || !p->edict)
		{
			oq_relay_reset (i);
			continue;
		}
		oq_seat *seat = &p->oasis_seat;
		if (r->worker)
		{
			int saved = oq_read (&r->job.done);
			if (!saved)
				continue;
			if (saved == 1 && !strcmp (seat->avatar, r->job.avatar) && seat->progress == (int)r->job.step)
			{
				seat->progress++;
				oq_relay_notice (i, oq_relay_goal (seat->progress));
			}
			else
				oq_relay_notice (i, "Check your phone. Reconnect to resume.");
			oq_relay_reset (i);
			r->hint = oq_now_ms () + (saved == 1 ? 750 : 10000);
			continue;
		}
		edict_t *zone = r->zone > 0 && r->zone < qcvm->num_edicts ? EDICT_NUM (r->zone) : NULL;
		int		 intact =
			zone && !zone->free && zone->v.solid == SOLID_TRIGGER && zone->v.targetname && !strcmp (PR_GetString (zone->v.targetname), "ow_relay_cell");
		int inside = intact;
		for (int axis = 0; axis < 3 && inside; axis++)
			if (p->edict->v.origin[axis] < zone->v.absmin[axis] || p->edict->v.origin[axis] > zone->v.absmax[axis])
				inside = 0;
		int64_t now = oq_now_ms ();
		int		left = ow_defence_tick (
			&r->hold, seat->avatar, now, (int64_t)(qcvm->time * 1000), !p->edict->free && p->edict->v.health > 0 && p->edict->v.deadflag == DEAD_NO, inside,
			intact);
		if (left < 0)
		{
			oq_relay_notice (i, "Transfer stopped. Return to the cell.");
			r->hint = now + 2000;
		}
		else if (!left)
			oq_relay_submit (i, OW_CELL_DEFENDED, now);
		else if (r->shown != (left + 999) / 1000)
		{
			char label[72];
			r->shown = (left + 999) / 1000;
			snprintf (label, sizeof (label), "Defend the power cell\n%d:%02d", r->shown / 60, r->shown % 60);
			oq_relay_notice (i, label);
		}
	}
}
#endif
