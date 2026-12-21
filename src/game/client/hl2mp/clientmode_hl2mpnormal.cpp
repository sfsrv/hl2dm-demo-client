//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Draws the normal TF2 or HL2 HUD.
//
// $Workfile:     $
// $Date:         $
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "clientmode_hl2mpnormal.h"
#include "vgui_int.h"
#include "hud.h"
#include <vgui/IInput.h>
#include <vgui/IPanel.h>
#include <vgui/ISurface.h>
#include <vgui_controls/AnimationController.h>
#include "iinput.h"
#include "hl2mpclientscoreboard.h"
#include "hl2mptextwindow.h"
#include "ienginevgui.h"
#include "glow_outline_effect.h"
#include "hl2mp_gamerules.h"
#include "debugoverlay_shared.h"
#include "view.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"
//-----------------------------------------------------------------------------
// Globals
//-----------------------------------------------------------------------------
vgui::HScheme g_hVGuiCombineScheme = 0;


// Instance the singleton and expose the interface to it.
IClientMode *GetClientModeNormal()
{
	static ClientModeHL2MPNormal g_ClientModeNormal;
	return &g_ClientModeNormal;
}

ClientModeHL2MPNormal* GetClientModeHL2MPNormal()
{
	Assert( dynamic_cast< ClientModeHL2MPNormal* >( GetClientModeNormal() ) );

	return static_cast< ClientModeHL2MPNormal* >( GetClientModeNormal() );
}

//-----------------------------------------------------------------------------
// Purpose: this is the viewport that contains all the hud elements
//-----------------------------------------------------------------------------
class CHudViewport : public CBaseViewport
{
private:
	DECLARE_CLASS_SIMPLE( CHudViewport, CBaseViewport );

protected:
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme )
	{
		BaseClass::ApplySchemeSettings( pScheme );

		gHUD.InitColors( pScheme );

		SetPaintBackgroundEnabled( false );
	}

	virtual IViewPortPanel *CreatePanelByName( const char *szPanelName );
};

int ClientModeHL2MPNormal::GetDeathMessageStartHeight( void )
{
	return m_pViewport->GetDeathMessageStartHeight();
}

IViewPortPanel* CHudViewport::CreatePanelByName( const char *szPanelName )
{
	IViewPortPanel* newpanel = NULL;

	if ( Q_strcmp( PANEL_SCOREBOARD, szPanelName) == 0 )
	{
		newpanel = new CHL2MPClientScoreBoardDialog( this );
		return newpanel;
	}
	else if ( Q_strcmp(PANEL_INFO, szPanelName) == 0 )
	{
		newpanel = new CHL2MPTextWindow( this );
		return newpanel;
	}
	else if ( Q_strcmp(PANEL_SPECGUI, szPanelName) == 0 )
	{
		newpanel = new CHL2MPSpectatorGUI( this );	
		return newpanel;
	}

	
	return BaseClass::CreatePanelByName( szPanelName ); 
}

//-----------------------------------------------------------------------------
// ClientModeHLNormal implementation
//-----------------------------------------------------------------------------
ClientModeHL2MPNormal::ClientModeHL2MPNormal()
{
	m_pViewport = new CHudViewport();
	m_pViewport->Start( gameuifuncs, gameeventmanager );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
ClientModeHL2MPNormal::~ClientModeHL2MPNormal()
{
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void ClientModeHL2MPNormal::Init()
{
	BaseClass::Init();

	// Load up the combine control panel scheme
	g_hVGuiCombineScheme = vgui::scheme()->LoadSchemeFromFileEx( enginevgui->GetPanel( PANEL_CLIENTDLL ), "resource/CombinePanelScheme.res", "CombineScheme" );
	if (!g_hVGuiCombineScheme)
	{
		Warning( "Couldn't load combine panel scheme!\n" );
	}
}


//-----------------------------------------------------------------------------
// Spectator xray, as in CS:GO (spec_show_xray): the outlines of the living players through walls,
// for SourceTV and the spectator team. Client side only: the glows are drawn from the entities
// the client already has.
//-----------------------------------------------------------------------------
static void Spec_Show_Xray_Changed( IConVar *pConVar, const char *pOldString, float flOldValue );
ConVar spec_show_xray( "spec_show_xray", "0", FCVAR_ARCHIVE, "If set to 1, you can see player outlines through walls in SourceTV and as a spectator", Spec_Show_Xray_Changed );

static int s_nXRayGlowHandles[ MAX_PLAYERS + 1 ];
static bool s_bXRayGlowsRegistered = false;

static bool CanSeeSpectatorOnlyTools()
{
	if ( engine->IsHLTV() )
		return true;

	C_BasePlayer *pLocal = C_BasePlayer::GetLocalPlayer();
	return pLocal && pLocal->GetTeamNumber() == TEAM_SPECTATOR;
}

static void UpdateXRayGlows()
{
	bool bXRay = spec_show_xray.GetBool() && CanSeeSpectatorOnlyTools();
	if ( !bXRay && !s_bXRayGlowsRegistered )
		return;

	if ( !s_bXRayGlowsRegistered )
	{
		for ( int i = 0; i <= MAX_PLAYERS; i++ )
			s_nXRayGlowHandles[ i ] = g_GlowObjectManager.RegisterGlowObject( NULL, Vector( 1, 1, 1 ), 0.8f, false, false, GLOW_FOR_ALL_SPLIT_SCREEN_SLOTS );
		s_bXRayGlowsRegistered = true;
	}

	C_BasePlayer *pLocal = C_BasePlayer::GetLocalPlayer();
	C_BasePlayer *pInEye = GetInEyeTarget();

	for ( int i = 1; i <= MAX_PLAYERS; i++ )
	{
		int nHandle = s_nXRayGlowHandles[ i ];
		C_BasePlayer *pPlayer = ( bXRay && i <= gpGlobals->maxClients ) ? UTIL_PlayerByIndex( i ) : NULL;
		if ( !pPlayer || pPlayer == pLocal || pPlayer == pInEye || !pPlayer->IsAlive() || pPlayer->IsDormant() )
		{
			g_GlowObjectManager.SetEntity( nHandle, NULL );
			g_GlowObjectManager.SetRenderFlags( nHandle, false, false );
			continue;
		}

		Vector vColor;
		switch ( pPlayer->GetTeamNumber() )
		{
		case TEAM_COMBINE:	vColor.Init( 114.0f / 255.0f, 155.0f / 255.0f, 221.0f / 255.0f ); break;	// blue
		case TEAM_REBELS:	vColor.Init( 224.0f / 255.0f, 175.0f / 255.0f, 86.0f / 255.0f ); break;	// yellow
		default:			vColor.Init( 242.0f / 255.0f, 117.0f / 255.0f, 117.0f / 255.0f ); break;	// deathmatch: red
		}

		g_GlowObjectManager.SetEntity( nHandle, pPlayer );
		g_GlowObjectManager.SetColor( nHandle, vColor );
		// through walls only, as in CS:GO
		g_GlowObjectManager.SetRenderFlags( nHandle, true, false );
	}
}

static void Spec_Show_Xray_Changed( IConVar *pConVar, const char *pOldString, float flOldValue )
{
	UpdateXRayGlows();
}

bool ClientModeHL2MPNormal::DoPostScreenSpaceEffects( const CViewSetup *pSetup )
{
	if ( !BaseClass::DoPostScreenSpaceEffects( pSetup ) )
		return false;

	UpdateXRayGlows();
	g_GlowObjectManager.RenderGlowEffects( pSetup, 0 );

	return true;
}

//-----------------------------------------------------------------------------
// Spectator xray, as in CS:GO: in the free and fixed cameras, a line from each living player's
// eyes to where he aims, with a box where it hits, fading with the distance from the camera
//-----------------------------------------------------------------------------
static void DrawXRayAimLines()
{
	if ( !spec_show_xray.GetBool() || !CanSeeSpectatorOnlyTools() )
		return;

	C_BasePlayer *pLocal = C_BasePlayer::GetLocalPlayer();
	if ( !pLocal || ( pLocal->GetObserverMode() != OBS_MODE_FIXED && pLocal->GetObserverMode() != OBS_MODE_ROAMING ) )
		return;

	const Vector &vecCamPos = MainViewOrigin();

	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		C_BasePlayer *pPlayer = UTIL_PlayerByIndex( i );
		if ( !pPlayer || pPlayer == pLocal || !pPlayer->IsAlive() || pPlayer->IsDormant() )
			continue;

		Vector aimDir;
		AngleVectors( pPlayer->EyeAngles(), &aimDir );
		Vector vecShootPos = pPlayer->EyePosition() + aimDir * 10;

		trace_t result;
		UTIL_TraceLine( pPlayer->EyePosition(), pPlayer->EyePosition() + 2000 * aimDir, MASK_SOLID|CONTENTS_DEBRIS|CONTENTS_HITBOX, pPlayer, COLLISION_GROUP_NONE, &result );

		float flMaxLength = 1024;
		float flLength = VectorLength( vecShootPos - vecCamPos );
		float flLengthEndPoint = VectorLength( result.endpos - vecCamPos );
		float flLengthLine = VectorLength( result.endpos - vecShootPos );
		float flAlpha = ( 1.0f - ( clamp( flLength, 0, flMaxLength ) / flMaxLength ) ) * 255.0f;
		float flAlphaEndPoint = ( 1.0f - ( clamp( flLengthEndPoint, 0, flMaxLength ) / flMaxLength ) ) * 180.0f;
		if ( flAlphaEndPoint > flAlpha )
			flAlpha = flAlphaEndPoint;

		// reduce alpha if the line is really short
		float flAlphaMult = clamp( flLengthLine, 0, 256.0f ) / 256.0f;
		flAlpha *= flAlphaMult;

		int r, g, b;
		switch ( pPlayer->GetTeamNumber() )
		{
		case TEAM_COMBINE:	r = 0;   g = 120; b = 240; break;	// blue
		case TEAM_REBELS:	r = 230; g = 128; b = 0;   break;	// orange
		default:			r = 240; g = 60;  b = 60;  break;	// deathmatch: red
		}

		debugoverlay->AddBoxOverlay( result.endpos, Vector( -1, -1, -1 ), Vector( 1, 1, 1 ), QAngle( 0, 0, 0 ), r, g, b, (int)flAlpha, 0.01f );
		debugoverlay->AddLineOverlayAlpha( result.endpos, vecShootPos, r, g, b, flAlpha, true, 0.01f );
	}
}

void ClientModeHL2MPNormal::Update()
{
	BaseClass::Update();

	DrawXRayAimLines();
}
