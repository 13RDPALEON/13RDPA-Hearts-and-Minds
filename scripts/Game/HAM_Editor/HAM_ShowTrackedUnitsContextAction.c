//------------------------------------------------------------------------------------------------
// Clic droit GM : marques locales des unités encore suivies (ennemi, allié, civil).
// Pas un objectif de carte : le texte « 13RDPA » n'est pas partagé ni sauvegardé.
//------------------------------------------------------------------------------------------------

class HAM_ShowTrackedUnitsContextAction : SCR_BaseContextAction
{
	void HAM_InitInfo(SCR_UIInfo info)
	{
		m_Info = info;
	}

	override bool CanBeShown(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags)
	{
		return true;
	}

	override bool CanBePerformed(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags)
	{
		return true;
	}

	override void Perform(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags, int param = -1)
	{
		SCR_EditorManagerEntity editor = SCR_EditorManagerEntity.GetInstance();
		if (!editor)
			return;

		PlayerManager players = GetGame().GetPlayerManager();
		if (!players)
			return;

		PlayerController controller = players.GetPlayerController(editor.GetPlayerID());
		SCR_PlayerController player = SCR_PlayerController.Cast(controller);
		if (!player)
			return;

		player.HAM_PurgeGhostEnemies();
	}
}

//------------------------------------------------------------------------------------------------
class HAM_TrackedUnitMarks
{
	protected static bool s_bShown;

	static void Collect(notnull array<float> xs, notnull array<float> zs, notnull array<int> kinds)
	{
		AIWorld aiWorld = GetGame().GetAIWorld();
		if (!aiWorld)
			return;

		array<AIAgent> agents = {};
		aiWorld.GetAIAgents(agents);
		foreach (AIAgent agent : agents)
		{
			if (xs.Count() >= 200)
				return;

			if (SCR_AIGroup.Cast(agent))
				continue;

			if (!agent)
				continue;

			IEntity body = agent.GetControlledEntity();
			if (!body || HAM_Util.PlayerIdOf(body) > 0)
				continue;

			CharacterControllerComponent controller = CharacterControllerComponent.Cast(body.FindComponent(CharacterControllerComponent));
			if (controller && controller.IsDead())
				continue;

			vector pos = HAM_Util.WorldOrigin(body);
			xs.Insert(pos[0]);
			zs.Insert(pos[2]);
			kinds.Insert(KindOf(body));
		}
	}

	static int ToggleLocal(array<float> xs, array<float> zs, array<int> kinds)
	{
		SCR_MapMarkerManagerComponent manager = SCR_MapMarkerManagerComponent.GetInstance();
		if (!manager)
			return 0;

		if (s_bShown)
		{
			ClearLocal(manager);
			s_bShown = false;
			return 0;
		}

		if (!xs || !zs || !kinds)
			return 0;

		int count = xs.Count();
		if (zs.Count() < count)
			count = zs.Count();
		if (kinds.Count() < count)
			count = kinds.Count();

		int shown = 0;
		for (int i = 0; i < count; i++)
		{
			SCR_MapMarkerBase marker = new SCR_MapMarkerBase();
			marker.SetType(SCR_EMapMarkerType.PLACED_CUSTOM);
			marker.SetWorldPos(xs[i], zs[i]);
			marker.SetCustomText(LabelOf(kinds[i]));
			marker.SetColorEntry(0);
			marker.SetIconEntry(0);
			manager.InsertStaticMarker(marker, true, false);
			shown++;
		}

		s_bShown = shown > 0;
		return shown;
	}

	protected static void ClearLocal(SCR_MapMarkerManagerComponent manager)
	{
		array<SCR_MapMarkerBase> markers = manager.GetStaticMarkers();
		if (!markers)
			return;

		array<SCR_MapMarkerBase> drop = {};
		foreach (SCR_MapMarkerBase marker : markers)
		{
			if (!marker)
				continue;

			string text = marker.GetCustomText();
			if (text == "13RDPA Ennemi" || text == "13RDPA Allie" || text == "13RDPA Civil" || text == "13RDPA Unite")
				drop.Insert(marker);
		}

		foreach (SCR_MapMarkerBase marker : drop)
			manager.RemoveStaticMarker(marker);
	}

	protected static int KindOf(IEntity body)
	{
		string key = HAM_Util.FactionKey(body);
		if (key == HAM_Units.ENEMY_FACTION)
			return 0;

		if (key == HAM_Units.PLAYER_FACTION)
			return 1;

		if (key == HAM_Units.CIVILIAN_FACTION)
			return 2;

		return 3;
	}

	protected static string LabelOf(int kind)
	{
		if (kind == 0)
			return "13RDPA Ennemi";

		if (kind == 1)
			return "13RDPA Allie";

		if (kind == 2)
			return "13RDPA Civil";

		return "13RDPA Unite";
	}
}
