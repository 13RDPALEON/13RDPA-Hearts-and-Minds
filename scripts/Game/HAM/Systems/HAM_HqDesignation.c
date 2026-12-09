//------------------------------------------------------------------------------------------------
// « Définir comme QG » : la base Conflit du maître désigné devient la base principale
// (fournitures, construction). Le Conflit ne retire pas le point de l'ancien QG :
// tant que cette base reste tenue, on peut toujours y réapparaître.
// Rien n'est transféré tout seul. La ligne de front ne bouge pas.
//------------------------------------------------------------------------------------------------

class HAM_HqDesignation
{
	static const ResourceName HQ_BASE_PREFAB = "{7E42BC76C7DD77DA}Prefabs/HAM/Bases/HAM_HQBase.et";
	static const float BASE_SEARCH_RADIUS = 150;

	//------------------------------------------------------------------------------------------------
	static SCR_CampaignMilitaryBaseComponent CurrentBase()
	{
		return ConflictBaseOf(HAM_Mission.s_sDesignatedHq);
	}

	//------------------------------------------------------------------------------------------------
	//! Base Conflit d'une base alliée : le QG du monde, ou la base posée sur un maître désigné.
	static SCR_CampaignMilitaryBaseComponent ConflictBaseOf(string baseName)
	{
		if (baseName == HAM_Mission.HQ_NAME)
			return HAM_Mission.s_HqBase;

		HAM_Cell cell = HAM_Mission.FindCell(baseName);
		if (!cell)
			return null;

		SCR_CampaignMilitaryBaseComponent base = HAM_Mission.FindBaseNear(cell.Pos(), BASE_SEARCH_RADIUS);
		if (!base || base == HAM_Mission.s_EnemyHqBase)
			return null;

		Faction faction = base.GetFaction();
		if (!faction || !HAM_Units.IsPlayerFaction(faction.GetFactionKey()))
			return null;

		return base;
	}

	//------------------------------------------------------------------------------------------------
	static bool CanDesignate(int playerId)
	{
		PlayerManager players = GetGame().GetPlayerManager();
		if (!players || playerId <= 0)
			return false;

		if (players.HasPlayerRole(playerId, EPlayerRole.GAME_MASTER))
			return true;

		if (players.HasPlayerRole(playerId, EPlayerRole.ADMINISTRATOR) || players.HasPlayerRole(playerId, EPlayerRole.SESSION_ADMINISTRATOR))
			return true;

		return HAM_GroupAccessHelper.IsPlayerWhitelisted(playerId);
	}

	//------------------------------------------------------------------------------------------------
	static bool Designate(string baseName, int playerId)
	{
		if (!HAM_Mission.IsRunning())
			return false;

		if (!CanDesignate(playerId))
		{
			HAM_Net.NotifyPlayer(playerId, "QG", "Action réservée au Game Master et aux identités du bloc groupAccess.", 6);
			return false;
		}

		if (!HAM_Mission.IsAlliedBase(baseName))
		{
			HAM_Net.NotifyPlayer(playerId, "QG", "Le tableau doit être dans une base tenue pour la désigner comme QG.", 6);
			return false;
		}

		if (baseName == HAM_Mission.s_sDesignatedHq)
		{
			HAM_Net.NotifyPlayer(playerId, "QG", baseName + " est déjà le QG.", 6);
			return false;
		}

		SCR_CampaignMilitaryBaseComponent newBase = EnsureBase(baseName);
		if (!newBase)
		{
			HAM_Net.NotifyPlayer(playerId, "QG", "La base Conflit n'a pas pu être posée ici.", 6);
			return false;
		}

		SCR_CampaignMilitaryBaseComponent oldBase = CurrentBase();
		Activate(newBase, oldBase, baseName);
		HAM_Mission.s_sDesignatedHq = baseName;
		FinishDesignation(newBase, baseName);
		HAM_Mission.MarkDirty();
		HAM_Mission.SaveNow();
		HAM_Mission.Notify("Nouveau QG", string.Format("%1 est désormais le QG : construction et versements s'y font. On peut toujours réapparaître sur l'ancien tant qu'il est tenu.", baseName), 12);
		Print(string.Format("[13RDPA H&M] QG désigné : %1 (joueur %2)", baseName, playerId), LogLevel.NORMAL);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static SCR_CampaignMilitaryBaseComponent EnsureBase(string baseName)
	{
		if (baseName == HAM_Mission.HQ_NAME)
			return HAM_Mission.s_HqBase;

		SCR_CampaignMilitaryBaseComponent existing = ConflictBaseOf(baseName);
		if (existing)
			return existing;

		HAM_Cell cell = HAM_Mission.FindCell(baseName);
		if (!cell)
			return null;

		Resource resource = Resource.Load(HQ_BASE_PREFAB);
		if (!resource || !resource.IsValid())
			return null;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = HAM_Util.FreeSpot(cell.Pos() + Vector(30, 0, 0), 40);
		IEntity entity = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
		if (!entity)
			return null;

		SCR_CampaignMilitaryBaseComponent base = SCR_CampaignMilitaryBaseComponent.Cast(entity.FindComponent(SCR_CampaignMilitaryBaseComponent));
		if (!base)
		{
			HAM_Util.Delete(entity);
			return null;
		}

		SCR_CampaignFaction faction = SCR_CampaignFaction.Cast(HAM_Util.FactionByKey(HAM_Units.PLAYER_FACTION));
		if (faction)
			base.SetFaction(faction);

		base.Initialize();
		HAM_Mission.DisableBasePatrols(base);
		return base;
	}

	//------------------------------------------------------------------------------------------------
	protected static void Activate(SCR_CampaignMilitaryBaseComponent newBase, SCR_CampaignMilitaryBaseComponent oldBase, string baseName)
	{
		if (!newBase)
			return;

		// Le maître a m_bCanBeHQ à 0 : SetAsHQ ne fait rien, puis l'ancien QG
		// perd le statut. Plus aucune base n'est un point valide.
		// L'ancien QG ne doit pas non plus être désactivé (stocks et point compris).
		if (oldBase && oldBase != newBase)
			oldBase.HAM_AllowHeadquarters();

		newBase.HAM_AllowHeadquarters();
		ArmSpawn(newBase);
		newBase.SetAsHQ(true);
		SetSpawnEnabled(newBase, true);
		ArmSpawn(newBase);
		if (oldBase && oldBase != newBase)
		{
			// Avant SetAsHQ(false) : sinon le contrôle radio, qui ne s'applique qu'aux bases
			// qui ne sont plus QG, efface la faction du point dans le même appel.
			SCR_CampaignMilitaryBaseComponent.HAM_RetainSpawn(oldBase);
			oldBase.SetAsHQ(false);
			SetSpawnEnabled(oldBase, true);
			ArmSpawn(oldBase);
		}

		KeepHeldSpawns(newBase, oldBase);
		CoverVanillaDepot(newBase, baseName);
		ArmRadio(newBase);
	}

	//------------------------------------------------------------------------------------------------
	protected static void SetSpawnEnabled(SCR_CampaignMilitaryBaseComponent base, bool enabled)
	{
		if (!base)
			return;

		SCR_SpawnPoint spawnPoint = base.GetSpawnPoint();
		if (spawnPoint)
			spawnPoint.SetSpawnPointEnabled_S(enabled);
	}

	//------------------------------------------------------------------------------------------------
	//! Faction joueur et point allumé. Ne touche pas au stock.
	protected static void ArmSpawn(SCR_CampaignMilitaryBaseComponent base)
	{
		if (!base)
			return;

		SCR_CampaignFaction faction = SCR_CampaignFaction.Cast(HAM_Util.FactionByKey(HAM_Units.PLAYER_FACTION));
		if (faction)
		{
			Faction current = base.GetFaction();
			if (!current || current.GetFactionKey() != HAM_Units.PLAYER_FACTION)
				base.SetFaction(faction);
		}

		SCR_SpawnPoint spawnPoint = base.GetSpawnPoint();
		if (!spawnPoint)
			return;

		if (spawnPoint.GetFactionKey() != HAM_Units.PLAYER_FACTION)
			spawnPoint.SetFactionKey(HAM_Units.PLAYER_FACTION);

		if (!spawnPoint.IsSpawnPointEnabled())
			spawnPoint.SetSpawnPointEnabled_S(true);
	}

	//------------------------------------------------------------------------------------------------
	//! Les autres bases tenues gardent leur point. On n'éteint pas le leur.
	protected static void KeepHeldSpawns(SCR_CampaignMilitaryBaseComponent newBase, SCR_CampaignMilitaryBaseComponent oldBase)
	{
		if (HAM_Mission.s_HqBase && HAM_Mission.s_HqBase != newBase)
		{
			SCR_CampaignMilitaryBaseComponent.HAM_RetainSpawn(HAM_Mission.s_HqBase);
			ArmSpawn(HAM_Mission.s_HqBase);
		}

		if (oldBase && oldBase != newBase)
		{
			SCR_CampaignMilitaryBaseComponent.HAM_RetainSpawn(oldBase);
			ArmSpawn(oldBase);
		}

		if (!HAM_Mission.s_aCells)
			return;

		foreach (HAM_Cell cell : HAM_Mission.s_aCells)
		{
			if (!cell || !cell.IsMasterPlayer())
				continue;

			SCR_CampaignMilitaryBaseComponent held = HAM_Mission.FindBaseNear(cell.Pos(), BASE_SEARCH_RADIUS);
			if (!held || held == HAM_Mission.s_EnemyHqBase)
				continue;

			SCR_CampaignMilitaryBaseComponent.HAM_RetainSpawn(held);
			ArmSpawn(held);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Le dépôt vanilla déjà posé entre dans le rayon de fournitures du QG.
	//! On n'en retire rien et on n'en pose pas un second.
	protected static void CoverVanillaDepot(SCR_CampaignMilitaryBaseComponent base, string baseName)
	{
		if (!base || !base.GetOwner() || baseName.IsEmpty())
			return;

		HAM_Cell cell = HAM_Mission.FindCell(baseName);
		if (!cell)
			return;

		vector origin = HAM_Util.WorldOrigin(base.GetOwner());
		float need = 0;
		foreach (HAM_Point slave : cell.m_aSlaves)
		{
			if (!slave || !slave.m_Def || slave.m_Def.m_eType != HAM_EMasterType.SUPPLY_VANILLA)
				continue;

			vector depot = slave.Pos();
			if (slave.m_Prop)
				depot = HAM_Util.WorldOrigin(slave.m_Prop);

			float dist = vector.DistanceXZ(origin, depot) + 40;
			if (dist > need)
				need = dist;
		}

		if (need < 60)
			return;

		base.HAM_ExtendSupplyRadius(need);
	}

	//------------------------------------------------------------------------------------------------
	//! La base qui devient QG doit couvrir les bases tenues, sinon leur point perd la faction.
	protected static void ArmRadio(SCR_CampaignMilitaryBaseComponent base)
	{
		if (!base || !base.GetOwner())
			return;

		SCR_CoverageRadioComponent radio = SCR_CoverageRadioComponent.Cast(base.GetOwner().FindComponent(SCR_CoverageRadioComponent));
		if (radio)
		{
			radio.SetIsSource(true);
			radio.SetPower(true);
		}

		vector origin = HAM_Util.WorldOrigin(base.GetOwner());
		float range = 3000;
		if (HAM_Mission.s_HqBase && HAM_Mission.s_HqBase.GetOwner())
		{
			float dist = vector.DistanceXZ(origin, HAM_Util.WorldOrigin(HAM_Mission.s_HqBase.GetOwner())) + 50;
			if (dist > range)
				range = dist;
		}

		if (HAM_Mission.s_aCells)
		{
			foreach (HAM_Cell cell : HAM_Mission.s_aCells)
			{
				if (!cell || !cell.IsMasterPlayer())
					continue;

				float dist = vector.DistanceXZ(origin, cell.Pos()) + 50;
				if (dist > range)
					range = dist;
			}
		}

		string key = string.Empty;
		SCR_Faction playerFaction = SCR_Faction.Cast(HAM_Util.FactionByKey(HAM_Units.PLAYER_FACTION));
		if (playerFaction)
			key = playerFaction.GetFactionRadioEncryptionKey();

		base.HAM_PublishRadio(range, key);
		HAM_RadioLink.ScheduleAnswer();
	}

	//------------------------------------------------------------------------------------------------
	protected static void FinishDesignation(SCR_CampaignMilitaryBaseComponent base, string baseName)
	{
		CoverVanillaDepot(base, baseName);
		ArmRadio(base);
	}

	//------------------------------------------------------------------------------------------------
	//! Base tenue, QG de départ ou QG désigné : le point reste au camp joueur.
	static bool HoldsSpawn(SCR_CampaignMilitaryBaseComponent base)
	{
		if (!base || !HAM_Mission.IsRunning())
			return false;

		if (base == HAM_Mission.s_HqBase || base == CurrentBase())
			return true;

		if (!base.GetOwner() || !HAM_Mission.s_aCells)
			return false;

		vector pos = HAM_Util.WorldOrigin(base.GetOwner());
		foreach (HAM_Cell cell : HAM_Mission.s_aCells)
		{
			if (!cell || !cell.IsMasterPlayer())
				continue;

			if (vector.DistanceXZ(pos, cell.Pos()) <= BASE_SEARCH_RADIUS)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Au boot : réapplique le QG sauvegardé.
	static void Restore()
	{
		string designated = HAM_Mission.s_sDesignatedHq;
		if (designated.IsEmpty() || designated == HAM_Mission.HQ_NAME || !HAM_Mission.IsAlliedBase(designated))
		{
			HAM_Mission.s_sDesignatedHq = HAM_Mission.HQ_NAME;
			SetSpawnEnabled(HAM_Mission.s_HqBase, true);
			return;
		}

		SCR_CampaignMilitaryBaseComponent base = EnsureBase(designated);
		if (!base)
		{
			HAM_Mission.s_sDesignatedHq = HAM_Mission.HQ_NAME;
			return;
		}

		GetGame().GetCallqueue().CallLater(DelayedActivate, 5000, false, designated);
	}

	//------------------------------------------------------------------------------------------------
	protected static void DelayedActivate(string designated)
	{
		if (HAM_Mission.s_sDesignatedHq != designated)
			return;

		Activate(ConflictBaseOf(designated), HAM_Mission.s_HqBase, designated);
	}

	//------------------------------------------------------------------------------------------------
	//! Le maître désigné tombe : le QG repart au QG de départ, la base posée sur la zone disparaît avec elle.
	static void OnCellLost(HAM_Cell cell)
	{
		SCR_CampaignMilitaryBaseComponent base = ConflictBaseOf(cell.m_sName);
		if (HAM_Mission.s_sDesignatedHq == cell.m_sName)
		{
			Activate(HAM_Mission.s_HqBase, base, HAM_Mission.HQ_NAME);
			HAM_Mission.s_sDesignatedHq = HAM_Mission.HQ_NAME;
			HAM_Mission.Notify("QG", string.Format("%1 est perdu : le QG revient au QG de départ.", cell.m_sName), 10);
		}

		if (base && base.GetOwner())
			HAM_Util.Delete(base.GetOwner());
	}
}
