#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include "scimitar/World.h"
int main(){
 printf("Entity.M41 %#x\n",(unsigned)offsetof(Entity,m_GlobalMatrix)+ (unsigned)offsetof(HookMath::Transform,M41));
 printf("Entity.m_Components %#x\n",(unsigned)offsetof(Entity,m_Components));
 printf("World.m_EntityManager %#x\n",(unsigned)offsetof(World,m_EntityManager));
 printf("EM.m_Entities %#x\n",(unsigned)offsetof(EntityManager,m_Entities));
 printf("BigArray size %u\n",(unsigned)sizeof(BaseBigArray<Reference>));
}
