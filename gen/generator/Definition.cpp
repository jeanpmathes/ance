#include "generator/Definition.h"

#include "generator/DefinitionRegistry.h"

Definition::Definition()
{
    DefinitionRegistry::registerDefinition(this);
}
