
#pragma once

#include "AtomVisibleColumnsSettings.generated.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

/** FAtomVisibleColumnsSettings
*
* Helper struct for adding visible column settings to an Atom Insights dashboard
* Used in conjunction with FVisibleColumnsSettingsMenu to populate a menu with enable/disable checkboxes for the columns in a table/tree
* Inherit from this in a USTRUCT that contains boolean UPROPERTIES for each column in the table, with names matching the column IDs with a 'b' prefix
* 
* e.g.
* Table : | Column01 | Column02 | Column03 |
* USTRUCT : bColumn01, bColumn02, bColumn03
*/
USTRUCT()
struct FAtomVisibleColumnsSettings
{
	GENERATED_BODY()

	virtual ~FAtomVisibleColumnsSettings() = default;

	CRI_API virtual bool GetIsVisible(const FName& ColumnId) const;
	CRI_API virtual void SetIsVisible(const FName& ColumnId, const bool bIsVisible);

	// Override in derived class to enable finding properties by name in the derived USTRUCT
	// E.g. return StaticStruct()->FindPropertyByName(PropertyName);
	CRI_API virtual const FProperty* FindProperty(const FName& PropertyName) const { return nullptr; }
};

#undef CRI_API