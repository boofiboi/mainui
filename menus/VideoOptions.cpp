/*
Copyright (C) 1997-2001 Id Software, Inc.

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

*/

#include "Framework.h"
#include "Bitmap.h"
#include "PicButton.h"
#include "Slider.h"
#include "CheckBox.h"
#include "YesNoMessageBox.h"
#include "SpinControl.h"
#include "StringArrayModel.h"

#define ART_BANNER	  	"gfx/shell/head_vidoptions"

#define LEGACY_VIEWSIZE 0

static const char *pUpscaleMethodNamesAll[] =
{
	L( "Off" ),
#ifdef _WIN32
	"AMD FSR4",
#else
	"AMD FSR3",
#endif
	"NVIDIA DLSS",
};

static const char *pUpscaleMethodNamesNoDlss[] =
{
	L( "Off" ),
#ifdef _WIN32
	"AMD FSR4",
#else
	"AMD FSR3",
#endif
};

static CStringArrayModel upscaleMethodModelAll( pUpscaleMethodNamesAll, V_ARRAYSIZE( pUpscaleMethodNamesAll ) );
static CStringArrayModel upscaleMethodModelNoDlss( pUpscaleMethodNamesNoDlss, V_ARRAYSIZE( pUpscaleMethodNamesNoDlss ) );

static const char *pUpscaleQualityNames[] =
{
	L( "Off" ),
	L( "Native AA" ),
	L( "Quality" ),
	L( "Balanced" ),
	L( "Performance" ),
	L( "Ultra Performance" ),
};

static const char *pVintageNames[] =
{
	L( "Off" ),
	L( "CRT" ),
	L( "200p" ),
	L( "480p" ),
	L( "720p" ),
};

static const char *pFrameGenNames2x[] =
{
	L( "Off" ),
	L( "On" ),
};

static const char *pFrameGenNames3x[] =
{
	L( "Off" ),
	L( "On" ),
	"3x",
};

static const char *pFrameGenNames4x[] =
{
	L( "Off" ),
	L( "On" ),
	"3x",
	"4x",
};

static CStringArrayModel frameGenModel2x( pFrameGenNames2x, V_ARRAYSIZE( pFrameGenNames2x ) );
static CStringArrayModel frameGenModel3x( pFrameGenNames3x, V_ARRAYSIZE( pFrameGenNames3x ) );
static CStringArrayModel frameGenModel4x( pFrameGenNames4x, V_ARRAYSIZE( pFrameGenNames4x ) );

static const char *pDenoiserNames[] =
{
	"ReBLUR",
	"RELAX",
};

static CStringArrayModel denoiserModel( pDenoiserNames, V_ARRAYSIZE( pDenoiserNames ) );

class CMenuVidOptions : public CMenuFramework
{
private:
	void _Init() override;
	void Reload() override;
	void Draw() override;

public:
	CMenuVidOptions() : CMenuFramework( "CMenuVidOptions" ) { }
	void SaveAndPopMenu() override;

	CMenuPicButton	done;

#if LEGACY_VIEWSIZE
	CMenuSlider	screenSize;
#endif
	CMenuCheckBox	detailtex;
	CMenuCheckBox	hudscale;
	CMenuYesNoMessageBox	msgBox;

	CMenuCheckBox vsync;
	CMenuCheckBox muzzleFlash;
	CMenuCheckBox nearestTextureFiltering;
	CMenuCheckBox noServerVis;
	CMenuCheckBox volumetric;
	CMenuCheckBox bloom;
	CMenuSlider bloomIntensity;
	CMenuCheckBox dirt;
	CMenuCheckBox indirect2Bounces;
	CMenuCheckBox waterWarp;
	CMenuCheckBox hdModels;
	CMenuCheckBox upscaledTextures;
	CMenuSpinControl frameGen;
	CMenuSpinControl upscaleMethod;
	CMenuSpinControl upscaleQuality;
	CMenuSpinControl vintage;
	CMenuSpinControl denoiser;
	void UpdateFrameGenStatus();
};

void CMenuVidOptions::SaveAndPopMenu( void )
{
#if LEGACY_VIEWSIZE
	screenSize.WriteCvar();
#endif
	detailtex.WriteCvar();
	hudscale.WriteCvar();

	CMenuFramework::SaveAndPopMenu();
}

void CMenuVidOptions::_Init( void )
{
	banner.SetPicture( ART_BANNER );

	done.SetNameAndStatus( L( "GameUI_OK" ), L( "Save and close options" ) );
	done.SetCoord( 72, 380 );
	done.SetPicture( PC_DONE );
	done.onReleased = VoidCb( &CMenuVidOptions::SaveAndPopMenu );

	static bool s_inCvarWrite = false;

	bool dlss_init_ok = (int)EngFuncs::GetCvarFloat( "_rt_dlss_available" ) != 0;
	upscaleMethod.SetNameAndStatus( "Upscaler", L( "Upscaling technique (AMD FSR or NVIDIA DLSS)" ) );
	upscaleMethod.SetRect( 260, 240, 270, 32 );
	upscaleMethod.SetCharSize( QM_SMALLFONT );
	upscaleMethod.Setup( dlss_init_ok ? &upscaleMethodModelAll : &upscaleMethodModelNoDlss );
	upscaleMethod.LinkCvar( "rt_upscale_method", CMenuEditable::CVAR_VALUE );
	upscaleMethod.bUpdateImmediately = true;
	upscaleMethod.onCvarWrite = []( CMenuBaseItem* pSelf, void* pExtra ) {
		if( s_inCvarWrite ) return;
		s_inCvarWrite = true;
		int val = int( static_cast< CMenuEditable* >( pSelf )->CvarValue() );
		bool dlss_ok = (int)EngFuncs::GetCvarFloat( "_rt_dlss_available" ) != 0;
		if( val == 2 && !dlss_ok )
		{
			val = 1;
		}
		EngFuncs::CvarSetValue( "rt_upscale_method", float( val ) );
		if( pSelf->Parent() )
		{
			CMenuVidOptions* parent = static_cast< CMenuVidOptions* >( pSelf->Parent() );
			if( val != 0 )
			{
				if( parent->vintage.CvarValue() != 0.0f )
				{
					parent->vintage.SetCurrentValue( 0.0f );
					EngFuncs::CvarSetValue( "rt_ef_vintage", 0.0f );
				}
				if( (int)parent->upscaleQuality.CvarValue() == 0 )
				{
					parent->upscaleQuality.SetCurrentValue( 2.0f );
					EngFuncs::CvarSetValue( "rt_upscale_quality", 2.0f );
				}
			}
			parent->UpdateFrameGenStatus();
		}
		s_inCvarWrite = false;
	};

	static CStringArrayModel upscaleQualityModel( pUpscaleQualityNames, V_ARRAYSIZE( pUpscaleQualityNames ) );
	upscaleQuality.SetNameAndStatus( "Upscale Quality", L( "Upscaling quality preset" ) );
	upscaleQuality.SetRect( 600, 240, 270, 32 );
	upscaleQuality.SetCharSize( QM_SMALLFONT );
	upscaleQuality.Setup( &upscaleQualityModel );
	upscaleQuality.LinkCvar( "rt_upscale_quality", CMenuEditable::CVAR_VALUE );
	upscaleQuality.bUpdateImmediately = true;
	upscaleQuality.onCvarWrite = []( CMenuBaseItem* pSelf, void* pExtra ) {
		if( s_inCvarWrite ) return;
		s_inCvarWrite = true;
		int val = int( static_cast< CMenuEditable* >( pSelf )->CvarValue() );
		EngFuncs::CvarSetValue( "rt_upscale_quality", float( val ) );
		if( pSelf->Parent() )
		{
			CMenuVidOptions* parent = static_cast< CMenuVidOptions* >( pSelf->Parent() );
			if( val != 0 )
			{
				if( parent->vintage.CvarValue() != 0.0f )
				{
					parent->vintage.SetCurrentValue( 0.0f );
					EngFuncs::CvarSetValue( "rt_ef_vintage", 0.0f );
				}
				if( (int)parent->upscaleMethod.CvarValue() == 0 )
				{
					float defaultMethod = ( (int)EngFuncs::GetCvarFloat( "_rt_dlss_available" ) != 0 ) ? 2.0f : 1.0f;
					parent->upscaleMethod.SetCurrentValue( defaultMethod );
					EngFuncs::CvarSetValue( "rt_upscale_method", defaultMethod );
				}
			}
			parent->UpdateFrameGenStatus();
		}
		s_inCvarWrite = false;
	};

	denoiser.SetNameAndStatus( "Denoiser", L( "NRD denoiser algorithm (ReBLUR or RELAX)" ) );
	denoiser.SetRect( 940, 240, 270, 32 );
	denoiser.SetCharSize( QM_SMALLFONT );
	denoiser.Setup( &denoiserModel );
	denoiser.LinkCvar( "rt_denoiser", CMenuEditable::CVAR_VALUE );
	denoiser.bUpdateImmediately = true;

	static CStringArrayModel vintageModel( pVintageNames, V_ARRAYSIZE( pVintageNames ) );
	vintage.SetNameAndStatus( "Vintage", L( "Pixelated vintage rendering filter" ) );
	vintage.SetRect( 260, 325, 270, 32 );
	vintage.SetCharSize( QM_SMALLFONT );
	vintage.Setup( &vintageModel );
	vintage.LinkCvar( "rt_ef_vintage", CMenuEditable::CVAR_VALUE );
	vintage.bUpdateImmediately = true;
	vintage.onCvarWrite = []( CMenuBaseItem* pSelf, void* pExtra ) {
		if( s_inCvarWrite ) return;
		s_inCvarWrite = true;
		int val = int( static_cast< CMenuEditable* >( pSelf )->CvarValue() );
		EngFuncs::CvarSetValue( "rt_ef_vintage", float( val ) );
		if( val != 0 && pSelf->Parent() )
		{
			CMenuVidOptions* parent = static_cast< CMenuVidOptions* >( pSelf->Parent() );
			if( parent->upscaleMethod.CvarValue() != 0.0f )
			{
				parent->upscaleMethod.SetCurrentValue( 0.0f );
				EngFuncs::CvarSetValue( "rt_upscale_method", 0.0f );
			}
			if( parent->upscaleQuality.CvarValue() != 0.0f )
			{
				parent->upscaleQuality.SetCurrentValue( 0.0f );
				EngFuncs::CvarSetValue( "rt_upscale_quality", 0.0f );
			}
			parent->UpdateFrameGenStatus();
		}
		s_inCvarWrite = false;
	};

	frameGen.SetNameAndStatus( L( "Frame Gen" ), L( "Frame generation is best used when FPS>60, utilizing it with any less FPS will result in massive amounts of frame delay" ) );
	frameGen.SetRect( 600, 325, 270, 32 );
	frameGen.SetCharSize( QM_SMALLFONT );
	frameGen.Setup( &frameGenModel2x );
	frameGen.LinkCvar( "rt_framegen", CMenuEditable::CVAR_VALUE );
	frameGen.bUpdateImmediately = true;
	frameGen.onCvarWrite = []( CMenuBaseItem* pSelf, void* pExtra ) {
		if( s_inCvarWrite ) return;
		s_inCvarWrite = true;
		float raw = static_cast< CMenuEditable* >( pSelf )->CvarValue();
		int val = ( raw >= 0.5f ) ? ( ( raw >= 100.0f ) ? 100 : int( raw + 0.5f ) ) : 0;
		int maxFg = 1;
		if( pSelf->Parent() )
		{
			CMenuVidOptions* parent = static_cast< CMenuVidOptions* >( pSelf->Parent() );
			int method = int( parent->upscaleMethod.CvarValue() );
			if( method == 2 )
			{
				if( int( EngFuncs::GetCvarFloat( "_rt_dlss_framegen_available" ) ) != 0 )
				{
					maxFg = int( EngFuncs::GetCvarFloat( "_rt_dlss_framegen_max" ) );
					if( maxFg < 1 ) maxFg = 1;
					if( maxFg > 3 ) maxFg = 3;
				}
				else
				{
					maxFg = 0;
				}
			}
			else
			{
				maxFg = ( int( EngFuncs::GetCvarFloat( "_rt_framegen_available" ) ) != 0 ) ? 1 : 0;
			}
		}
		if( val > maxFg )
		{
			val = maxFg;
		}
		if( val < 0 )
		{
			val = 0;
		}
		static_cast< CMenuSpinControl* >( pSelf )->SetCurrentValue( float( val ) );
		EngFuncs::CvarSetValue( "rt_framegen", float( val ) );
		s_inCvarWrite = false;
	};

	vsync.SetNameAndStatus( L( "VSync" ), L( "Enable vertical synchronization" ) );
	vsync.SetCoord( 260, 390 );

	nearestTextureFiltering.SetNameAndStatus( L( "Pixelated textures" ), L( "Disable texture filtering for pixelated retro texture look" ) );
	nearestTextureFiltering.SetCoord( 260, 430 );

	volumetric.SetNameAndStatus( L( "Volumetrics" ), L( "Enable ray-traced volumetric lighting and fog" ) );
	volumetric.SetCoord( 260, 470 );

	dirt.SetNameAndStatus( L( "Lens dirt" ), L( "Lens dirt effect on bright light sources" ) );
	dirt.SetCoord( 260, 510 );

	hudscale.SetNameAndStatus( L( "Auto scale HUD" ), L( "Automatically scale HUD to match screen resolution" ) );
	hudscale.SetCoord( 260, 550 );

	upscaledTextures.SetNameAndStatus( L( "Upscaled textures" ), L( "Download and enable Half-Life: ReSrced upscaled textures (requires restart)" ) );
	upscaledTextures.SetCoord( 260, 590 );
	SET_EVENT_MULTI( upscaledTextures.onChanged,
	{
		CMenuCheckBox *cb = (CMenuCheckBox *)pSelf;
		cb->bChecked = ( EngFuncs::GetCvarFloat( "rt_upscaled_textures" ) != 0.0f && EngFuncs::GetCvarFloat( "rt_texpack_installed" ) != 0.0f );
		EngFuncs::ClientCmd( false, "rt_texpack_toggle\n" );
	});

	muzzleFlash.SetNameAndStatus( L( "Muzzle flash" ), L( "Ray-traced dynamic light for weapon muzzle flashes" ) );
	muzzleFlash.SetCoord( 600, 390 );

	noServerVis.SetNameAndStatus( L( "No server cull" ), L( "Disable server-side PVS culling so entire map geometry is ray-traced" ) );
	noServerVis.SetCoord( 600, 430 );

	bloom.SetNameAndStatus( L( "Bloom" ), L( "Bloom post-processing on glowing and bright surfaces" ) );
	bloom.SetCoord( 600, 470 );

	bloomIntensity.SetNameAndStatus( L( "Bloom intensity" ), L( "Strength of the bloom post-processing effect" ) );
	bloomIntensity.Setup( 0.05f, 0.4f, 0.01f );
	bloomIntensity.SetCoord( 940, 420 );

	detailtex.SetNameAndStatus( L( "Detail textures" ), L( "Enable high-frequency detail textures overlay" ) );
	detailtex.SetCoord( 600, 510 );

	indirect2Bounces.SetNameAndStatus( L( "2nd indirect bounce" ), L( "Calculate second bounce of indirect ray-traced lighting" ) );
	indirect2Bounces.SetCoord( 600, 550 );

	waterWarp.SetNameAndStatus( L( "Underwater warp" ), L( "Screen distortion effect when submerged underwater" ) );
	waterWarp.SetCoord( 600, 590 );

	hdModels.SetNameAndStatus( L( "HD models" ), L( "Enable High Definition models from _hd content folder (requires reload/restart)" ) );
	hdModels.SetCoord( 600, 630 );

	msgBox.SetMessage( L( "^1WARNING: This is an experimental option and turning it on might break mods!^7\n\nReload the game or reconnect to the server to apply the settings."));
	msgBox.onNegative.pExtra = &hudscale;
	SET_EVENT_MULTI( msgBox.onNegative,
	{
		CMenuCheckBox *cb = (CMenuCheckBox *)pExtra;

		cb->bChecked = false;
		cb->SetCvarValue( 0.0f );
	});

	SET_EVENT_MULTI( hudscale.onChanged,
	{
		CMenuVidOptions *parent = (CMenuVidOptions *)pSelf->Parent();

		if( EngFuncs::ClientInGame( ))
		{
			parent->msgBox.Show();
		}
	});

	SET_EVENT_MULTI( hudscale.onCvarWrite,
	{
		CMenuCheckBox *cb = (CMenuCheckBox *)pSelf;

		if( cb->bChecked )
		{
			EngFuncs::CvarSetValue( cb->CvarName(), 1024.0f );
		}
		else
		{
			EngFuncs::CvarSetValue( cb->CvarName(), 0.0f );
		}
	});

	SET_EVENT_MULTI( hudscale.onCvarGet,
	{
		CMenuCheckBox *cb = (CMenuCheckBox *)pSelf;

		cb->bChecked = EngFuncs::GetCvarFloat( cb->CvarName() ) >= 640.0f;
	});

	AddItem( banner );
	AddItem( done );
#if LEGACY_VIEWSIZE
	AddItem( screenSize );
#endif
	AddItem( upscaleMethod );
	AddItem( upscaleQuality );
	AddItem( frameGen );
	AddItem( vintage );
	AddItem( vsync );
	AddItem( muzzleFlash );
	AddItem( nearestTextureFiltering );
	AddItem( noServerVis );
	AddItem( volumetric );
	AddItem( bloom );
	AddItem( bloomIntensity );
	AddItem( dirt );
	AddItem( detailtex );
	AddItem( indirect2Bounces );
	AddItem( waterWarp );
	AddItem( hudscale );
	AddItem( upscaledTextures );
	AddItem( hdModels );
	AddItem( denoiser );

#if LEGACY_VIEWSIZE
	screenSize.LinkCvar( "viewsize" );
#endif

	detailtex.LinkCvar( "r_detailtextures" );
	hudscale.LinkCvar( "hud_scale" );

	hdModels.LinkCvar( "fs_mount_hd" );
	hdModels.bUpdateImmediately = true;
	vsync.LinkCvar( "rt_vsync" );
	vsync.bUpdateImmediately = true;
	muzzleFlash.LinkCvar( "rt_mzlflash" );
	muzzleFlash.bUpdateImmediately = true;
	nearestTextureFiltering.LinkCvar( "rt_texture_nearest" );
	nearestTextureFiltering.bUpdateImmediately = true;
	noServerVis.LinkCvar( "sv_novis" );
	noServerVis.bUpdateImmediately = true;
	volumetric.LinkCvar( "rt_volume_type" );
	volumetric.bUpdateImmediately = true;
	bloom.LinkCvar( "rt_bloom" );
	bloom.bUpdateImmediately = true;
	bloomIntensity.LinkCvar( "rt_bloom_intensity" );
	bloomIntensity.onChanged = CMenuEditable::WriteCvarCb;
	dirt.LinkCvar( "rt_bloom_dirt_enable" );
	dirt.bUpdateImmediately = true;
	indirect2Bounces.LinkCvar( "rt_indir2bounces" );
	indirect2Bounces.bUpdateImmediately = true;
	waterWarp.LinkCvar( "rt_ef_water" );
	waterWarp.bUpdateImmediately = true;
}

void CMenuVidOptions::Draw( void )
{
	upscaledTextures.bChecked = ( EngFuncs::GetCvarFloat( "rt_upscaled_textures" ) != 0.0f && EngFuncs::GetCvarFloat( "rt_texpack_installed" ) != 0.0f );

	CMenuFramework::Draw();

	UI_DrawRectangleExt( 260 * uiStatic.scaleX, 374 * uiStatic.scaleY, 950 * uiStatic.scaleX, 2 * uiStatic.scaleY, uiColorHelp, 1, QM_TOP | QM_BOTTOM );
}

void CMenuVidOptions::UpdateFrameGenStatus( void )
{
	bool gl_active = !strnicmp( EngFuncs::GetCvarString( "r_refdll_loaded" ), "gl", 2 );
	int method = (int)upscaleMethod.CvarValue();
	int maxFg = 0;
	if( method == 2 )
	{
		if( (int)EngFuncs::GetCvarFloat( "_rt_dlss_framegen_available" ) != 0 )
		{
			maxFg = (int)EngFuncs::GetCvarFloat( "_rt_dlss_framegen_max" );
			if( maxFg < 1 ) maxFg = 1;
			if( maxFg > 3 ) maxFg = 3;
		}
	}
	else
	{
		maxFg = ( (int)EngFuncs::GetCvarFloat( "_rt_framegen_available" ) != 0 ) ? 1 : 0;
	}

	if( maxFg >= 3 )
	{
		frameGen.Setup( &frameGenModel4x );
	}
	else if( maxFg == 2 )
	{
		frameGen.Setup( &frameGenModel3x );
	}
	else
	{
		frameGen.Setup( &frameGenModel2x );
	}

	float raw = EngFuncs::GetCvarFloat( "rt_framegen" );
	int cur = ( raw >= 0.5f ) ? ( ( raw >= 100.0f ) ? 100 : int( raw + 0.5f ) ) : 0;
	if( maxFg > 0 && cur > maxFg )
	{
		cur = maxFg;
		EngFuncs::CvarSetValue( "rt_framegen", float( cur ) );
	}
	else if( maxFg == 0 )
	{
		cur = 0;
	}
	frameGen.SetCurrentValue( float( cur ) );
	frameGen.SetGrayed( !gl_active || maxFg <= 0 );
	frameGen.SetInactive( !gl_active || maxFg <= 0 );
}

void CMenuVidOptions::Reload()
{
	bool gl_active = !strnicmp( EngFuncs::GetCvarString( "r_refdll_loaded" ), "gl", 2 );

	detailtex.SetGrayed( !gl_active );
	detailtex.SetInactive( !gl_active );

	bool rt_active = gl_active;
	bool fsr3_ok = (int)EngFuncs::GetCvarFloat( "_rt_fsr3_available" ) != 0;
	bool dlss_ok = (int)EngFuncs::GetCvarFloat( "_rt_dlss_available" ) != 0;

	if( dlss_ok )
	{
		upscaleMethod.Setup( &upscaleMethodModelAll );
	}
	else
	{
		upscaleMethod.Setup( &upscaleMethodModelNoDlss );
		if( (int)upscaleMethod.CvarValue() > 1 )
		{
			upscaleMethod.SetCurrentValue( fsr3_ok ? 1.0f : 0.0f );
			EngFuncs::CvarSetValue( "rt_upscale_method", fsr3_ok ? 1.0f : 0.0f );
		}
	}

	upscaleMethod.SetGrayed( !rt_active || (!fsr3_ok && !dlss_ok) );
	upscaleMethod.SetInactive( !rt_active || (!fsr3_ok && !dlss_ok) );
	upscaleQuality.SetGrayed( !rt_active || (!fsr3_ok && !dlss_ok) );
	upscaleQuality.SetInactive( !rt_active || (!fsr3_ok && !dlss_ok) );
	vintage.SetGrayed( !rt_active );
	vintage.SetInactive( !rt_active );
	vsync.SetGrayed( !rt_active );
	vsync.SetInactive( !rt_active );
	muzzleFlash.SetGrayed( !rt_active );
	muzzleFlash.SetInactive( !rt_active );
	nearestTextureFiltering.SetGrayed( !rt_active );
	nearestTextureFiltering.SetInactive( !rt_active );
	noServerVis.SetGrayed( !rt_active );
	noServerVis.SetInactive( !rt_active );
	volumetric.SetGrayed( !rt_active );
	volumetric.SetInactive( !rt_active );
	bloom.SetGrayed( !rt_active );
	bloom.SetInactive( !rt_active );
	bloomIntensity.SetGrayed( !rt_active || !(int)EngFuncs::GetCvarFloat( "rt_bloom" ));
	bloomIntensity.SetInactive( !rt_active );
	dirt.SetGrayed( !rt_active || !(int)EngFuncs::GetCvarFloat( "rt_bloom" ));
	dirt.SetInactive( !rt_active );
	indirect2Bounces.SetGrayed( !rt_active );
	indirect2Bounces.SetInactive( !rt_active );
	waterWarp.SetGrayed( !rt_active );
	waterWarp.SetInactive( !rt_active );
	denoiser.SetGrayed( !rt_active );
	denoiser.SetInactive( !rt_active );
	const char *texpack_state = EngFuncs::GetCvarString( "rt_texpack_state" );
	bool texpack_ok = rt_active && texpack_state != NULL && texpack_state[0] != '\0';
	upscaledTextures.SetGrayed( !texpack_ok );
	upscaledTextures.SetInactive( !texpack_ok );
	upscaledTextures.bChecked = ( EngFuncs::GetCvarFloat( "rt_upscaled_textures" ) != 0.0f && EngFuncs::GetCvarFloat( "rt_texpack_installed" ) != 0.0f );

	CMenuFramework::Reload();
	UpdateFrameGenStatus();
}

ADD_MENU( menu_vidoptions, CMenuVidOptions, UI_VidOptions_Menu );
