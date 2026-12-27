// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SLMontageTools.generated.h"

class UAnimMontage;
class UAnimSequenceBase;
class UAnimNotifyState;

/**
 * İçerik betikleri (headless Python) için montaj yardımcıları. Python bir montajın parça listesini
 * değiştirebilir ama süresini yeniden hesaplatamaz; çok parçalı montajlar (havadan iniş) bunu kullanır.
 */
UCLASS()
class SOULSLIKE_API USLMontageTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// Parçalardan süreyi yeniden hesaplar ve montaja yazar; yeni süreyi döner (editör dışında 0)
	UFUNCTION(BlueprintCallable, Category = "SoulsLike|Editor")
	static float RefreshMontageLength(UAnimMontage* Montage);

	// Animasyonu montajın ilk slot izinin sonuna ekler, oraya SectionName bölümünü açar ve
	// bölüm bitince NextSection'a geçer (ör. block'a ikinci darbe animasyonu). Başarıyı döner.
	UFUNCTION(BlueprintCallable, Category = "SoulsLike|Editor")
	static bool AppendSection(UAnimMontage* Montage, UAnimSequenceBase* Animation, FName SectionName, FName NextSection);

	// Montajın SON bölümünü ve onun parçasını siler (AppendSection'ın tersi). Başarıyı döner.
	UFUNCTION(BlueprintCallable, Category = "SoulsLike|Editor")
	static bool RemoveLastSection(UAnimMontage* Montage, FName SectionName);

	// Bildirimleri "Sınıf(etiket)@başlangıç+süre" listesi olarak döner (Python montaj bildirimlerini okuyamaz)
	UFUNCTION(BlueprintCallable, Category = "SoulsLike|Editor")
	static FString DescribeNotifies(const UAnimSequenceBase* Animation);

	// Source montajdaki ilk StateClass bildirim durumunu (ayarlarıyla, ör. Motion Warping hedef adı) kopyalayıp
	// Target'a Start..Start+Duration aralığında ekler. Başarıyı döner.
	UFUNCTION(BlueprintCallable, Category = "SoulsLike|Editor")
	static bool AddNotifyStateCopy(UAnimMontage* Target, const UAnimMontage* Source, TSubclassOf<UAnimNotifyState> StateClass,
		float Start, float Duration);

	// Montajdaki ilk StateClass bildirim durumunu Start..Start+Duration aralığına taşır (ör. warp penceresini uzatmak).
	// Başarıyı döner.
	UFUNCTION(BlueprintCallable, Category = "SoulsLike|Editor")
	static bool SetNotifyStateWindow(UAnimMontage* Target, TSubclassOf<UAnimNotifyState> StateClass, float Start, float Duration);

	// İlk yuvanın ilk parçasını klipte AnimStart saniyesinden başlatır (baştaki boş kısmı atar); montaj boyunu yeniler.
	// Başarıyı döner.
	UFUNCTION(BlueprintCallable, Category = "SoulsLike|Editor")
	static bool TrimFirstSegmentStart(UAnimMontage* Target, float AnimStart);

	// Tam bir kılıç kesişini (WeaponTrace) içine alan ötelemeli warp pencerelerini kesiş başlangıçlarından böler:
	// her parça bir sonraki kesişin başında biter, kesişlerin kendisi warpsız oynar. Eklenen yeni pencere sayısını döner.
	UFUNCTION(BlueprintCallable, Category = "SoulsLike|Editor")
	static int32 SplitWarpAtSwings(UAnimMontage* Target);

	// Target'a Time anında oyun olayı bildirimi (USLAnimNotify_GameplayEvent, etiket adı ile) ekler
	UFUNCTION(BlueprintCallable, Category = "SoulsLike|Editor")
	static bool AddGameplayEventNotify(UAnimMontage* Target, FName EventTagName, float Time);

	// Bölümleri "Ad@başlangıç->sonraki" listesi olarak döner (betikten okumak için)
	UFUNCTION(BlueprintCallable, Category = "SoulsLike|Editor")
	static FString DescribeSections(const UAnimMontage* Montage);
};
